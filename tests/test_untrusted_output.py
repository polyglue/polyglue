import os
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = "record Point { x: int32; y: int32; }\n"


def project(root: Path, source: str = SOURCE) -> Compiler:
    root.mkdir(exist_ok=True)
    config = root / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\ntargets: {c: {}}\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_a_planted_backup_symlink_is_rejected_without_following_it(tmp_path):
    compiler = project(tmp_path / "module")
    outside = tmp_path / "outside"
    outside.mkdir()
    keep = outside / "keep.txt"
    keep.write_text("unowned", encoding="utf-8")
    generated = tmp_path / "module/generated"
    generated.mkdir()
    (generated / ".support.polyglue-previous").symlink_to(outside, target_is_directory=True)

    with pytest.raises(SemanticError) as raised:
        compiler.copy_support()

    assert raised.value.code == "OUTPUT_UNOWNED"
    assert keep.read_text(encoding="utf-8") == "unowned"
    assert sorted(path.name for path in outside.iterdir()) == ["keep.txt"]
    assert not (generated / "support").exists()


def test_a_planted_backup_without_a_manifest_is_never_discarded(tmp_path):
    compiler = project(tmp_path / "module")
    backup = tmp_path / "module/generated/.support.polyglue-previous"
    backup.mkdir(parents=True)
    (backup / "user.txt").write_text("mine", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        compiler.copy_support()

    assert raised.value.code == "OUTPUT_UNOWNED"
    assert (backup / "user.txt").read_text(encoding="utf-8") == "mine"


def test_regeneration_never_writes_through_a_hard_linked_owned_file(tmp_path):
    compiler = project(tmp_path / "module")
    root = tmp_path / "generated"
    compiler.generate("c", root)
    header = root / "c/demo/point.h"
    original = header.read_bytes()
    outside = tmp_path / "outside.h"
    outside.write_bytes(original)
    header.unlink()
    os.link(outside, header)

    compiler = project(tmp_path / "module", SOURCE.replace("int32", "int64"))
    compiler.generate("c", root)

    assert outside.read_bytes() == original
    assert "int64_t x" in header.read_text(encoding="utf-8")


@pytest.mark.parametrize("name", ["../escape.h", "/absolute.h", "nested/../../escape.h", "CON.h", ".hidden/file.h", "a\\b.h"])
def test_a_generated_path_outside_the_bundle_is_rejected_before_writing(tmp_path, monkeypatch, name):
    compiler = project(tmp_path / "module")
    monkeypatch.setattr(Compiler, "render", lambda *arguments: {name: b"payload"})

    with pytest.raises(SemanticError) as raised:
        compiler.generate("cpp", tmp_path / "generated")

    assert raised.value.code == "OUTPUT_INVENTORY"
    assert sorted(path.name for path in tmp_path.iterdir()) == ["module"]


def test_a_deeply_nested_manifest_is_rejected_without_replacing_the_bundle(tmp_path):
    compiler = project(tmp_path / "module")
    root = tmp_path / "generated"
    compiler.generate("c", root)
    manifest = root / "polyglue-manifest.json"
    nested = "[" * 32_000 + "]" * 32_000
    manifest.write_text(nested, encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        compiler.generate("c", root, overwrite_owned=True)

    assert raised.value.code == "OUTPUT_UNOWNED"
    assert manifest.read_text(encoding="utf-8") == nested
