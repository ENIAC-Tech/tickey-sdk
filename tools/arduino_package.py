"""Assemble the bundled graphics sources and FreeType wrappers for Arduino/PIO."""

import argparse
import json
import re
import shutil
from os.path import relpath
from pathlib import Path
from urllib.parse import quote, unquote, urlsplit

from package import (
    AI_ROOT_FILES,
    ARDUINO_PANEL_VARIANT,
    LICENSE_FILES,
    STARTER_FILES,
    collect,
    ignored,
    panel_archive,
    require_ai_development_files,
    require_distribution_licenses,
)

ROOT = Path(__file__).resolve().parents[1]
PRODUCT_URL = "https://www.eniacelec.com/products/tickey"
REPOSITORY = "https://github.com/ENIAC-Tech/tickey-sdk"
AUTHOR = "ENIAC TECHNOLOGY LIMITED"
SUMMARY = "SDK for genuine TICKEY hardware only."
DESCRIPTION = (
    "Buttons, display, graphics, fonts, NFC, power and external NAND. "
    "Section 3A limits access by Anthropic and its models, including Claude. "
    "See LICENSE, LICENSE-PANEL.txt and THIRD_PARTY_NOTICES.txt."
)


def copy_sources(source, destination, **options):
    """Use the same exclusions as the IDF exporter for every copied tree."""

    def skip(_directory, names):
        return [name for name in names if ignored(name)]

    shutil.copytree(source, destination, ignore=skip, **options)


def assemble(output):
    if output.exists():
        raise ValueError("Output must be a new directory")
    version = re.search(
        r'^version:\s*"([^"]+)"',
        (ROOT / "idf_component.yml").read_text(encoding="utf-8"),
        re.M,
    ).group(1)
    # Scan the inputs before flattening paths or writing any files.
    paths = collect(ROOT)
    require_ai_development_files(
        lambda name: (ROOT / name).read_bytes(),
        (path.relative_to(ROOT).as_posix() for path in paths),
    )
    require_distribution_licenses(ROOT)
    binary = panel_archive(ROOT, ARDUINO_PANEL_VARIANT)
    output.mkdir(parents=True)
    copy_dependencies(output)
    patch_loaders(output)
    copy_distribution_files(output, binary)
    write_metadata(output, version)
    print("Arduino/PlatformIO distribution assembled with binary-only panel.")


def copy_dependencies(output):
    copy_sources(ROOT / "src", output / "src")
    copy_sources(ROOT / "third_party/lgfx/src", output / "src", dirs_exist_ok=True)
    # Arduino recursively compiles src; only include the legacy NAND backend.
    nand = ROOT / "third_party/spi_nand_flash"
    for folder in ("include", "priv_include"):
        copy_sources(nand / folder, output / "src", dirs_exist_ok=True)
    copy_sources(ROOT / "third_party/dhara/dhara", output / "src/dhara")
    for name in json.loads((nand / "sources.json").read_text(encoding="utf-8")):
        target = output / "src/nand_vendor" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(nand / "src" / name, target)
    (output / "extras").mkdir(exist_ok=True)
    shutil.copy2(nand / "LICENSE", output / "extras/LICENSE-spi_nand_flash.txt")
    shutil.copy2(
        ROOT / "third_party/dhara/LICENSE", output / "extras/LICENSE-dhara.txt"
    )
    bundle_freetype(output)


def bundle_freetype(output):
    copy_sources(ROOT / "third_party/freetype", output / "extras/freetype")
    copy_sources(
        ROOT / "third_party/freetype/upstream/include",
        output / "src",
        dirs_exist_ok=True,
    )
    for p in (ROOT / "third_party/freetype/port").glob("*.h"):
        shutil.copy2(p, output / "src" / p.name)
    wrappers = output / "src/freetype_modules"
    wrappers.mkdir()
    sources = (ROOT / "third_party/freetype/sources.cmake").read_text(encoding="utf-8")
    for i, path in enumerate(
        re.findall(r'"\$\{TICKET_FREETYPE_ROOT\}/([^\"]+\.c)"', sources)
    ):
        (wrappers / f"module_{i}.c").write_text(
            '#define FT2_BUILD_LIBRARY\n#define FT_CONFIG_MODULES_H <freetype_modules.h>\n#define FT_CONFIG_OPTIONS_H <freetype_options.h>\n#include "../../extras/freetype/'
            + path
            + '"\n',
            encoding="utf-8",
        )


def patch_loaders(output):
    # Keep the Arduino loader consistent with the IDF compiler's forced include.
    base = output / "src/lgfx/v1/LGFXBase.cpp"
    base.write_text(
        '// Modified for TICKEY: instantiate the optimized FreeType adapter.\n#include "../../gfx/lovyangfx_ttf_font.hpp"\n'
        + base.read_text(encoding="utf-8"),
        encoding="utf-8",
    )
    header = output / "src/Tickey.h"
    header.write_text(
        '#include "tickey/ArduinoCompatibility.h"\n'
        + header.read_text(encoding="utf-8"),
        encoding="utf-8",
    )


def copy_distribution_files(output, binary):
    dest = output / "src/esp32s3"
    dest.mkdir()
    shutil.copy2(binary, dest / binary.name)
    shutil.copy2(binary.with_name("manifest.json"), dest / "manifest.json")
    for name in (*LICENSE_FILES, "NOTICE", "README.md", *AI_ROOT_FILES):
        shutil.copy2(ROOT / name, output / name)
    shutil.copy2(
        ROOT / "third_party/lgfx/license.txt",
        output / "extras/LICENSE-LovyanGFX.txt",
    )
    copy_sources(ROOT / "examples/arduino", output / "examples")
    for name in ("examples/AGENTS.md", *STARTER_FILES):
        destination = output / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / name, destination)
    copy_sources(ROOT / "docs", output / "docs")
    for page in [output / "README.md", *(output / "docs").rglob("*.md")]:
        rewrite_links(output, page)


def rewrite_links(output, page):
    base = output.resolve()

    def target(match):
        label, link = match.groups()
        url = urlsplit(link)
        if url.scheme or url.netloc or not url.path or url.path.startswith("/"):
            return match.group(0)
        path = (page.parent / unquote(url.path)).resolve()
        if not path.is_relative_to(base):
            return label.removeprefix("!")[1:-1]
        if path.exists():
            return match.group(0)
        relative = path.relative_to(base)
        if relative.parts[:2] == ("examples", "arduino"):
            sketch = output / "examples" / Path(*relative.parts[2:])
            if sketch.exists():
                local = quote(Path(relpath(sketch, page.parent)).as_posix())
                return f"{label}({url._replace(path=local).geturl()})"
        source = ROOT / relative
        if source.exists():
            mode = "tree" if source.is_dir() else "blob"
            remote_path = url._replace(path=quote(relative.as_posix())).geturl()
            return f"{label}({REPOSITORY}/{mode}/master/{remote_path})"
        return label.removeprefix("!")[1:-1]

    page.write_text(
        re.sub(
            r"(!?\[[^\]\n]*\])\(([^)\s]+)\)",
            target,
            page.read_text(encoding="utf-8"),
        ),
        encoding="utf-8",
    )


def write_metadata(output, version):
    (output / "library.properties").write_text(
        f"name=TICKEY\nversion={version}\nauthor={AUTHOR}\nmaintainer={AUTHOR}\n"
        f"sentence={SUMMARY}\nparagraph={DESCRIPTION}\n"
        f"category=Device Control\nurl={PRODUCT_URL}\narchitectures=esp32\n"
        "includes=Tickey.h\nprecompiled=true\nldflags=-ltickey_panel\n",
        encoding="utf-8",
    )
    # PlatformIO Core 6.2 rejects custom SPDX LicenseRef identifiers.
    (output / "library.json").write_text(
        json.dumps(
            {
                "name": "TICKEY",
                "version": version,
                "description": f"{SUMMARY} {DESCRIPTION}",
                "authors": [{"name": AUTHOR, "url": PRODUCT_URL, "maintainer": True}],
                "homepage": PRODUCT_URL,
                "repository": {"type": "git", "url": f"{REPOSITORY}.git"},
                "frameworks": ["arduino"],
                "platforms": ["espressif32"],
                "build": {"extraScript": "platformio-build.py"},
                "export": {
                    "include": [
                        "src",
                        "extras",
                        "examples",
                        "docs",
                        *LICENSE_FILES,
                        "NOTICE",
                        "README.md",
                        *AI_ROOT_FILES,
                        "library.json",
                        "library.properties",
                        "platformio-build.py",
                    ]
                },
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    (output / "platformio-build.py").write_text(
        'from pathlib import Path\nImport("env", "pio_lib_builder")\nenv.Append(LIBPATH=[str(Path(pio_lib_builder.path) / "src/esp32s3")], LIBS=["tickey_panel"])\n',
        encoding="utf-8",
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--output", type=Path, required=True)
    assemble(p.parse_args().output)
