"""Create a deterministic, allowlisted SDK archive without private source or keys."""

import argparse
import hashlib
import json
import re
import zipfile
from pathlib import Path

from compliance import check_fonts, check_notices

ROOT = Path(__file__).resolve().parents[1]
TREES = (
    "src",
    "lib",
    "cmake",
    "third_party/lgfx",
    "third_party/freetype",
    "third_party/dhara",
    "third_party/spi_nand_flash",
    "examples",
    "docs",
)
LICENSE_FILES = ("LICENSE", "LICENSE-PANEL.txt", "THIRD_PARTY_NOTICES.txt")
AI_ROOT_FILES = ("AGENTS.md", "CLAUDE.md")
STARTER_FILES = tuple(
    f"examples/starter/{name}"
    for name in (
        "AGENTS.md",
        "CLAUDE.md",
        "README.md",
        "App.h",
        "starter.ino",
        "platformio.ini",
        "CMakeLists.txt",
        "sdkconfig.defaults",
        "main/CMakeLists.txt",
        "main/main.cpp",
    )
)
AI_DEVELOPMENT_FILES = (
    *AI_ROOT_FILES,
    "examples/AGENTS.md",
    "docs/ai-development.md",
    "docs/hardware.md",
    "docs/troubleshooting.md",
    *STARTER_FILES,
)
ARDUINO_PANEL_VARIANT = "5.4-arduino"
PANEL_ARCHIVES = {
    variant: f"lib/esp32s3/idf-{variant}/libtickey_panel.a"
    for variant in ("5.4", "6.0", ARDUINO_PANEL_VARIANT)
}
PANEL_FIELDS = {
    "schema", "abi", "target", "idf_version", "driver_release",
    "signing_tier", "archive_sha256", "freertos_hz", "spiram",
}
FILES = (
    "Kconfig",
    "CMakeLists.txt",
    "idf_component.yml",
    "README.md",
    *AI_ROOT_FILES,
    *LICENSE_FILES,
    "NOTICE",
    "dependencies.lock.json",
    "tools/arduino_package.py",
    "tools/package.py",
    "tools/compliance.py",
)
FORBIDDEN = {
    "work",
    "build",
    "dist",
    ".git",
    ".github",
    "__pycache__",
    "managed_components",
    ".pio",
    ".development",
}


def ignored(name):
    return (
        name in FORBIDDEN
        or name.startswith(("build-", "build_"))
        or name in {"sdkconfig", "sdkconfig.old", ".pytest_cache", ".ruff_cache"}
    )


def panel_archive(root, variant):
    """Check the archive for the requested toolchain before creating any output."""
    binary = root / PANEL_ARCHIVES[variant]
    manifest = json.loads(binary.with_name("manifest.json").read_text(encoding="utf-8"))
    if set(manifest) != PANEL_FIELDS:
        raise ValueError(f"Unexpected panel manifest fields for {variant}")
    data = binary.read_bytes()
    if re.search(rb"(?:[A-Za-z]:[\\/]|/(?:home|Users|mnt)/)[ -~]+\.(?:cpp|cc|c|h)\x00", data):
        raise ValueError(f"Local build path in panel archive {variant}")
    if hashlib.sha256(data).hexdigest() != manifest["archive_sha256"]:
        raise ValueError(f"Panel archive {variant} does not match release manifest")
    return binary


def require_distribution_licenses(root):
    for name in (*LICENSE_FILES, "NOTICE"):
        license_file = root / name
        if not license_file.is_file() or not license_file.read_bytes().strip():
            raise ValueError(f"Missing distribution license: {name}")

    check_notices(root)


def collect(root):
    result = []
    for tree in TREES:
        if (root / tree).is_symlink():
            raise ValueError("Symlink not allowed in export: " + tree)
        if not (root / tree).exists():
            continue
        for path in (root / tree).rglob("*"):
            if path.is_symlink():
                raise ValueError("Symlink not allowed in export: " + str(path))
            relative = path.relative_to(root)
            if any(ignored(part) for part in relative.parts):
                continue
            if path.is_file():
                result.append(path)
    for name in FILES:
        path = root / name
        if path.is_symlink() or path.parent.is_symlink():
            raise ValueError("Symlink not allowed in export: " + name)
        if path.is_file():
            result.append(path)
    verified_fonts = set()
    if (root / "dependencies.lock.json").is_file():
        names = (path.relative_to(root).as_posix() for path in result)
        verified_fonts = check_fonts(
            root, names, lambda name: (root / name).read_bytes(), idf=True
        )
    for path in result:
        validate_input(root, path, verified_fonts)
    names = sorted(path.relative_to(root).as_posix() for path in result)
    # Export the template itself, leaving out files generated while trying it locally.
    return [
        root / name
        for name in names
        if not name.startswith("examples/starter/") or name in STARTER_FILES
    ]


def require_ai_development_files(read, names):
    names = set(names)
    for path in AI_DEVELOPMENT_FILES:
        if path not in names:
            raise ValueError(f"Missing AI development file: {path}")
        if not read(path).strip():
            raise ValueError(f"Empty AI development file: {path}")


def validate_input(root, path, verified_fonts):
    name = path.name.lower()
    relative = path.relative_to(root).as_posix()
    if path.suffix.lower() == ".a" and relative not in PANEL_ARCHIVES.values():
        raise ValueError("Private/build material in public export: " + str(path))
    if (
        name.endswith(
            (
                ".key",
                ".pem",
                ".elf",
                ".obj",
                ".o",
                ".bin",
                ".exe",
                ".p12",
                ".pfx",
                ".zip",
                ".pyc",
                ".apk",
                ".ipa",
                ".aab",
                ".keystore",
                ".jks",
            )
        )
        or (name.endswith(".map") and relative not in verified_fonts)
        or name == ".env"
        or name.startswith(".env.")
        or "wave" in name
        or name in {"spectrapanel.cpp", "spectrapanel.h", "panel_api.cpp"}
    ):
        raise ValueError("Private/build material in public export: " + str(path))
    if re.search(
        rb"(?m)^-----BEGIN (?:[A-Z]+ )?PRIVATE KEY-----\r?\n[A-Za-z0-9+/=\r\n]{32,}",
        path.read_bytes(),
    ):
        raise ValueError("Secret in export")


def package(root, output, flat=False):
    paths = collect(root)
    require_ai_development_files(
        lambda name: (root / name).read_bytes(),
        (path.relative_to(root).as_posix() for path in paths),
    )
    require_distribution_licenses(root)
    for variant in PANEL_ARCHIVES:
        panel_archive(root, variant)
    output.parent.mkdir(parents=True, exist_ok=True)
    if output.exists():
        raise ValueError("Package already exists; choose a new output path")
    hashes = {}
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in paths:
            relative = path.relative_to(root).as_posix()
            data = path.read_bytes()
            info = zipfile.ZipInfo(
                ("" if flat else "tickey-sdk/") + relative, (2020, 1, 1, 0, 0, 0)
            )
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)
            hashes[relative] = hashlib.sha256(data).hexdigest()
    output.with_suffix(".files.json").write_text(
        json.dumps(hashes, indent=2) + "\n", encoding="utf-8"
    )
    print(
        f"{output.name}: {len(paths)} files; SHA-256 {hashlib.sha256(output.read_bytes()).hexdigest()}"
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--flat", action="store_true")
    a = p.parse_args()
    package(ROOT, a.output, a.flat)
