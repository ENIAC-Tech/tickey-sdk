import hashlib
import json
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from compliance import check_fonts, check_licenses, check_notices  # noqa: E402
from package import collect, require_distribution_licenses  # noqa: E402


def test_locked_sdk_sources():
    names = [path.relative_to(ROOT).as_posix() for path in collect(ROOT)]

    def read(name):
        return (ROOT / name).read_bytes()

    check_fonts(ROOT, names, read, idf=True)
    check_licenses(ROOT, read, idf=True)
    check_notices(ROOT)


@pytest.fixture
def font_sources(tmp_path):
    source = "third_party/lgfx"
    data = {
        "IPA/ja.map": b"first\nsecond\n",
        "lvgl/lv_font_example.c": b"/* font */\n",
    }
    (tmp_path / "dependencies.lock.json").write_text(
        json.dumps({
            "LovyanGFX": {
                "source": source,
                "fonts": {
                    name: hashlib.sha256(content).hexdigest()
                    for name, content in data.items()
                },
            },
        }),
        encoding="utf-8",
    )
    return data


@pytest.mark.parametrize("idf", [True, False])
def test_locked_font_inventory(tmp_path, font_sources, idf):
    prefix = "third_party/lgfx/" if idf else ""
    files = {
        f"{prefix}src/lgfx/Fonts/{name}": data.replace(b"\n", b"\r\n")
        for name, data in font_sources.items()
    }
    check_fonts(tmp_path, files, files.__getitem__, idf=idf)

    map_name = f"{prefix}src/lgfx/Fonts/IPA/ja.map"
    files[map_name] = b"changed"
    with pytest.raises(ValueError, match="differs.*IPA/ja.map"):
        check_fonts(tmp_path, files, files.__getitem__, idf=idf)

    del files[map_name]
    with pytest.raises(ValueError, match="Missing.*IPA/ja.map"):
        check_fonts(tmp_path, files, files.__getitem__, idf=idf)


@pytest.mark.parametrize(
    "path, error",
    [
        ("src/lgfx/Fonts/lvgl/lv_font_unlisted.c", "Unlisted font asset"),
        ("src/lgfx/Fonts/Custom/other.h", "Unlisted font asset"),
        ("src/lgfx/Fonts/IPA/other.map", "Unlisted font asset"),
        ("examples/demo/new.WOFF", "Unlisted font asset"),
        ("data/font.ttf", "Unlisted font asset"),
        ("examples/demo/ja.map", "Unlisted map file"),
    ],
)
@pytest.mark.parametrize("idf", [True, False])
def test_unlisted_assets_block_distribution(path, error, idf):
    if idf and path.startswith("src/lgfx/Fonts/"):
        path = "third_party/lgfx/" + path
    with pytest.raises(ValueError, match=error):
        check_fonts(ROOT, [path], lambda _: b"", idf=idf)


def test_export_accepts_only_the_locked_font_map(tmp_path, font_sources):
    for name, content in font_sources.items():
        path = tmp_path / "third_party/lgfx/src/lgfx/Fonts" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)

    assert tmp_path / "third_party/lgfx/src/lgfx/Fonts/IPA/ja.map" in collect(tmp_path)

    other_map = tmp_path / "src/ja.map"
    other_map.parent.mkdir()
    other_map.write_bytes(font_sources["IPA/ja.map"])
    with pytest.raises(ValueError, match="Unlisted map file"):
        collect(tmp_path)


def test_no_distribution_without_notices(tmp_path):
    for name in ("LICENSE", "LICENSE-PANEL.txt", "NOTICE"):
        (tmp_path / name).write_text("license")
    with pytest.raises(ValueError, match="THIRD_PARTY_NOTICES"):
        require_distribution_licenses(tmp_path)


def test_altered_dependency_license_is_rejected():
    with pytest.raises(ValueError, match="Incorrect third-party license"):
        check_licenses(ROOT, lambda _: b"changed", idf=False)
