import json
import re
import sys
import zipfile
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from arduino_package import assemble  # noqa: E402
from package import (  # noqa: E402
    AI_DEVELOPMENT_FILES,
    PANEL_ARCHIVES,
    ROOT,
    collect,
    package,
    panel_archive,
)
from release_gate import check_tree, sdk_version  # noqa: E402


def test_private_source_and_key_fail_closed(tmp_path):
    source = tmp_path / "src"
    source.mkdir()
    (source / "Tickey.h").write_text("// public")
    private = source / "SpectraPanel.cpp"
    private.write_text("// private")
    with pytest.raises(ValueError, match="Private"):
        collect(tmp_path)
    private.unlink()
    key = source / "innocent.txt"
    key.write_text("-----BEGIN PRIVATE KEY-----\n" + "A" * 64 + "\n")
    with pytest.raises(ValueError, match="Secret"):
        collect(tmp_path)


def test_build_and_git_content_are_not_exported(tmp_path):
    (tmp_path / "src/.git").mkdir(parents=True)
    (tmp_path / "src/build").mkdir()
    (tmp_path / "src/Tickey.h").write_text("// public")
    (tmp_path / "src/.git/config").write_text("must not ship")
    (tmp_path / "src/build/private.elf").write_bytes(b"ELF")
    assert [p.name for p in collect(tmp_path)] == ["Tickey.h"]


def test_storage_sources_config_and_licenses_ship():
    root = Path(__file__).resolve().parents[1]
    names = {p.relative_to(root).as_posix() for p in collect(root)}
    assert {
        "Kconfig",
        "src/storage/ExternalFlash.h",
        "src/storage/NandBackend.cpp",
        "third_party/spi_nand_flash/LICENSE",
        "third_party/dhara/LICENSE",
        "third_party/spi_nand_flash/src/nand_impl.c",
        "third_party/dhara/dhara/map.c",
        "cmake/storage.cmake",
    } <= names


@pytest.mark.parametrize(
    "name",
    [
        "firmware.bin",
        "debug.elf",
        "unreviewed.a",
        "bundle.zip",
        "app.p12",
        "private.apk",
        "private.ipa",
        ".env.local",
    ],
)
def test_binary_outputs_do_not_ship(tmp_path, name):
    source = tmp_path / "src"
    source.mkdir()
    (source / name).write_bytes(b"private")
    with pytest.raises(ValueError, match="Private"):
        collect(tmp_path)


def test_arduino_preflight_rejects_private_source(tmp_path, monkeypatch):
    import arduino_package

    monkeypatch.setattr(arduino_package, "ROOT", tmp_path)
    (tmp_path / "idf_component.yml").write_text('version: "0.1.0"')
    (tmp_path / "src").mkdir()
    (tmp_path / "src/panel_api.cpp").write_text("// private")
    output = tmp_path / "output"
    with pytest.raises(ValueError, match="Private"):
        arduino_package.assemble(output)
    assert not output.exists()


def test_generated_files_skipped_by_both_exports(tmp_path):
    from arduino_package import copy_sources

    source = tmp_path / "src"
    (source / "build-debug").mkdir(parents=True)
    (source / "build-debug/app.bin").write_bytes(b"test")
    (source / "sdkconfig").write_text("local")
    (source / "Tickey.h").write_text("// public")
    assert collect(tmp_path) == [source / "Tickey.h"]
    output = tmp_path / "output"
    copy_sources(source, output)
    assert list(output.iterdir()) == [output / "Tickey.h"]


def test_starter_excludes_local_files_and_checks_for_keys(tmp_path):
    starter = tmp_path / "examples/starter"
    starter.mkdir(parents=True)
    (starter / "App.h").write_text("// public")
    (starter / "sdkconfig.old").write_text("local")
    (starter / ".gitignore").write_text("local")
    (starter / "scratch.txt").write_text("local")
    (starter / "test").mkdir()
    (starter / "test/local.cpp").write_text("// local")
    assert collect(tmp_path) == [starter / "App.h"]

    (starter / "local.key").write_text("private")
    with pytest.raises(ValueError, match="Private"):
        collect(tmp_path)


@pytest.mark.parametrize("path", AI_DEVELOPMENT_FILES)
@pytest.mark.parametrize("idf", [False, True], ids=["arduino-pio", "idf"])
def test_release_gate_rejects_missing_ai_development_file(path, idf):
    names = set(AI_DEVELOPMENT_FILES) - {path}
    contents = dict.fromkeys(names, b"file contents")
    with pytest.raises(
        ValueError, match=f"Missing AI development file: {re.escape(path)}"
    ):
        check_tree(contents.__getitem__, names, "0.1.0", idf=idf)


def test_release_gate_rejects_empty_ai_development_file():
    contents = dict.fromkeys(AI_DEVELOPMENT_FILES, b"file contents")
    contents["examples/starter/App.h"] = b" \r\n"
    with pytest.raises(
        ValueError, match=r"Empty AI development file: examples/starter/App\.h"
    ):
        check_tree(contents.__getitem__, contents, "0.1.0")


def test_arduino_and_platformio_use_the_arduino_panel(tmp_path):
    output = tmp_path / "TICKEY"
    assemble(output)
    variant = ROOT / "lib/esp32s3/idf-5.4-arduino"
    destination = "src/esp32s3/libtickey_panel.a"
    names = [p.relative_to(output).as_posix() for p in output.rglob("*") if p.is_file()]
    version = sdk_version((ROOT / "idf_component.yml").read_text(encoding="utf-8"))

    def read(name):
        return (output / name).read_bytes()

    assert read(destination) == (variant / "libtickey_panel.a").read_bytes()
    assert read("src/esp32s3/manifest.json") == (variant / "manifest.json").read_bytes()
    metadata = json.loads(read("library.json"))
    assert {"AGENTS.md", "CLAUDE.md", "examples", "docs"} <= set(
        metadata["export"]["include"]
    )
    check_tree(read, names, version)

    native = ROOT / "lib/esp32s3/idf-5.4/libtickey_panel.a"

    def read_wrong_archive(name):
        return native.read_bytes() if name == destination else read(name)

    with pytest.raises(ValueError, match="Incorrect panel archive for 5.4-arduino"):
        check_tree(read_wrong_archive, names, version)


def test_idf_export_keeps_native_and_arduino_panel_archives(tmp_path):
    output = tmp_path / "sdk.zip"
    package(ROOT, output, flat=True)
    version = sdk_version((ROOT / "idf_component.yml").read_text(encoding="utf-8"))

    with zipfile.ZipFile(output) as archive:
        for variant in ("5.4", "6.0", "5.4-arduino"):
            folder = f"lib/esp32s3/idf-{variant}"
            for name in ("libtickey_panel.a", "manifest.json"):
                path = f"{folder}/{name}"
                assert archive.read(path) == (ROOT / path).read_bytes()
        check_tree(archive.read, archive.namelist(), version, idf=True)


@pytest.mark.parametrize("variant", PANEL_ARCHIVES)
def test_panel_exports_only_public_metadata(tmp_path, variant):
    binary = tmp_path / PANEL_ARCHIVES[variant]
    binary.parent.mkdir(parents=True)
    manifest = binary.with_name("manifest.json")
    metadata = json.loads((ROOT / PANEL_ARCHIVES[variant]).with_name("manifest.json").read_bytes())
    manifest.write_text(json.dumps({**metadata, "internal_note": "test"}))
    with pytest.raises(ValueError, match="Unexpected panel manifest fields"):
        panel_archive(tmp_path, variant)

    manifest.write_text(json.dumps(metadata))
    binary.write_bytes(b"object\x00Z:/build/local/driver.cpp\x00")
    with pytest.raises(ValueError, match="Local build path"):
        panel_archive(tmp_path, variant)
