"""Check the SDK's bundled font and license inventory."""

import hashlib
import json
import re
from pathlib import PurePosixPath

LICENSE_PATHS = {
    "third_party/lgfx/license.txt": "extras/LICENSE-LovyanGFX.txt",
    "third_party/dhara/LICENSE": "extras/LICENSE-dhara.txt",
    "third_party/spi_nand_flash/LICENSE": "extras/LICENSE-spi_nand_flash.txt",
    "third_party/freetype/upstream/docs/FTL.TXT": "extras/freetype/upstream/docs/FTL.TXT",
}
FONT_EXTENSIONS = {".ttf", ".ttc", ".otf", ".woff", ".woff2", ".bdf", ".pcf", ".vlw"}


def check_fonts(root, names, read, *, idf):
    """Verify the bundled font inventory and return its verified paths."""
    graphics = json.loads(
        (root / "dependencies.lock.json").read_text(encoding="utf-8")
    )["LovyanGFX"]
    prefix = graphics["source"] + "/" if idf else ""
    allowed = {
        prefix + "src/lgfx/Fonts/" + name: digest
        for name, digest in graphics["fonts"].items()
    }
    found = set()
    for name in names:
        if name in allowed:
            data = read(name).replace(b"\r\n", b"\n")
            if hashlib.sha256(data).hexdigest() != allowed[name]:
                raise ValueError(f"Font differs from locked source: {name}")
            found.add(name)
            continue
        path = PurePosixPath(name.lower())
        if (
            "fonts" in path.parts
            or path.suffix in FONT_EXTENSIONS
            or path.name.startswith("lv_font_")
        ):
            raise ValueError(f"Unlisted font asset: {name}")
        if path.suffix == ".map":
            raise ValueError(f"Unlisted map file: {name}")
    missing = allowed.keys() - found
    if missing:
        raise ValueError(f"Missing built-in graphics font: {min(missing)}")
    if not found:
        raise ValueError("Empty built-in graphics font inventory")
    return found


def check_notices(root):
    notices = (root / "THIRD_PARTY_NOTICES.txt").read_bytes()
    for source in LICENSE_PATHS:
        text = (root / source).read_bytes()
        blocks = [text]
        if source.endswith("/lgfx/license.txt"):
            # Upstream combines several licenses between Start/End markers.
            blocks = re.findall(rb"v+Startv+\s*(.*?)\s*\^+End\^+", text, re.S)
            if len(blocks) != 4:
                raise ValueError("Unexpected LovyanGFX license layout")
        for block in blocks:
            if not block.strip() or b" ".join(block.split()) not in b" ".join(
                notices.split()
            ):
                raise ValueError(
                    f"Missing full license in THIRD_PARTY_NOTICES.txt: {source}"
                )
    for credit in (
        b"lovyan03",
        b"Adafruit Industries",
        b"Matthew Rodusek",
        b"LVGL Kft",
        b"Project Nayuki",
        b"kikuchan",
        b"FreeType Team",
        b"ChaN",
        b"M5Stack",
        b"Dominic Szablewski",
    ):
        if credit not in notices:
            raise ValueError(f"Missing attribution: {credit.decode()}")


def check_licenses(root, read, *, idf):
    for source, flattened in LICENSE_PATHS.items():
        name = source if idf else flattened
        if read(name) != (root / source).read_bytes():
            raise ValueError(f"Incorrect third-party license: {name}")
