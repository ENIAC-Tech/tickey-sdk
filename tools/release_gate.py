"""Verify version, licenses and production drivers in the registry archives."""

import argparse
import json
import re
import tarfile
import zipfile
from pathlib import Path

from compliance import check_fonts, check_licenses, check_notices
from package import (
    ARDUINO_PANEL_VARIANT,
    LICENSE_FILES,
    PANEL_ARCHIVES,
    ROOT,
    panel_archive,
    require_ai_development_files,
)


def sdk_version(manifest):
    match = re.search(
        r'^version:\s*["\x27]?(\d+\.\d+\.\d+)["\x27]?\s*$', manifest, re.M
    )
    if not match:
        raise ValueError("Expected a stable SDK version in idf_component.yml")
    return match.group(1)


def check_tree(read, names, version, *, idf=False):
    require_ai_development_files(read, names)
    check_fonts(ROOT, names, read, idf=idf)
    check_licenses(ROOT, read, idf=idf)
    for path in (
        *LICENSE_FILES,
        "NOTICE",
        "docs/tickey.webp",
        "docs/tickey-display.webp",
    ):
        if read(path) != (ROOT / path).read_bytes():
            raise ValueError(f"Distribution file differs from source: {path}")
    if idf:
        if sdk_version(read("idf_component.yml").decode()) != version:
            raise ValueError("Incorrect ESP component version")
        read("third_party/lgfx/src/LovyanGFX.hpp")
    else:
        properties = read("library.properties").decode().splitlines()
        metadata = json.loads(read("library.json"))
        if f"version={version}" not in properties or metadata["version"] != version:
            raise ValueError("Incorrect Arduino or PlatformIO version")
        read("src/LovyanGFX.hpp")
    read("src/Tickey.h")
    sketch = "examples/arduino/factory-test" if idf else "examples/factory-test"
    for source in (ROOT / "examples/arduino/factory-test").iterdir():
        if source.suffix in {".ino", ".h"}:
            read(f"{sketch}/{source.name}")
    if idf:
        read("examples/idf/factory-test/main/main.cpp")
        read("examples/idf/factory-test/sdkconfig.defaults")
    for variant in PANEL_ARCHIVES if idf else (ARDUINO_PANEL_VARIANT,):
        archive = panel_archive(ROOT, variant)
        folder = archive.parent.relative_to(ROOT).as_posix() if idf else "src/esp32s3"
        manifest = read(f"{folder}/manifest.json")
        if json.loads(manifest)["signing_tier"] != "production":
            raise ValueError(f"Invalid signing tier for panel archive {variant}")
        if manifest != archive.with_name("manifest.json").read_bytes():
            raise ValueError(f"Incorrect panel manifest for {variant}")
        if read(f"{folder}/{archive.name}") != archive.read_bytes():
            raise ValueError(f"Incorrect panel archive for {variant}")


def check(dist, tag=None):
    version = sdk_version((ROOT / "idf_component.yml").read_text(encoding="utf-8"))
    if tag is not None and tag != f"v{version}":
        raise ValueError(f"Expected SDK tag v{version}")
    check_notices(ROOT)
    with zipfile.ZipFile(dist / "TICKEY-Arduino.zip") as arduino:
        names = [
            entry.filename.removeprefix("TICKEY/")
            for entry in arduino.infolist()
            if not entry.is_dir()
        ]
        check_tree(lambda path: arduino.read("TICKEY/" + path), names, version)
    for filename, idf in [
        (f"tickey_{version}.tgz", True),
        ("tickey-pio.tar.gz", False),
    ]:
        with tarfile.open(dist / filename) as archive:
            files = {Path(m.name).as_posix(): m for m in archive if m.isfile()}
            if not idf and any(not name.isascii() for name in files):
                raise ValueError("PlatformIO requires ASCII filenames")
            check_tree(
                lambda path: archive.extractfile(files[path]).read(),
                files,
                version,
                idf=idf,
            )
    return version


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dist", type=Path)
    parser.add_argument("--tag")
    args = parser.parse_args()
    print(check(args.dist, args.tag))
