from pathlib import Path

import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_discovery import discover_sources
from polyglue.source_loader import load_source_units


def make_file(path: Path, content: str = "") -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return path


def test_default_discovery_is_relative_and_sorted(tmp_path, monkeypatch):
    manifest = make_file(tmp_path / "module[1]" / "module.yaml", "module: {name: domain}")
    root = manifest.parent
    first = make_file(root / "idl" / "a.idl")
    second = make_file(root / "idl" / "deep" / "b.idl")
    make_file(root / "idl" / "ignored.IDL")
    make_file(root / "idl" / "ignored.txt")
    make_file(root / "outside.idl")
    (root / "idl" / "folder.idl").mkdir()
    monkeypatch.chdir(tmp_path)
    paths = discover_sources(manifest)
    assert paths == (first, second)
    assert len(load_source_units({("domain",): paths})) == 2


def test_explicit_paths_globs_exclusions_and_deduplication(tmp_path):
    manifest = make_file(tmp_path / "module" / "module.yaml")
    root = manifest.parent
    first = make_file(root / "idl" / "a.idl")
    make_file(root / "idl" / "deep" / "b.idl")
    third = make_file(tmp_path / "shared" / "c.idl")
    paths = discover_sources(manifest, ["idl/**/*.idl", "idl/a.idl", "../shared/*.idl", (third.parent / "*.idl").as_posix(), third.as_posix()], excludes=["idl/deep/*.idl", "absent.idl"])
    assert paths == (first, third)
    assert discover_sources(manifest, []) == ()
    assert discover_sources(manifest, ["idl/*.idl"], excludes=["idl/*.idl"]) == ()
    assert discover_sources(third.parent / "c.idl") == ()
    assert discover_sources(manifest, ["idl/a.idl"], excludes=["idl/a.idl"]) == ()


@pytest.mark.parametrize("pattern", ["", None, "bad\x00path", "idl/**x.idl", "no-match/*.idl"])
def test_invalid_source_patterns(tmp_path, pattern):
    manifest = make_file(tmp_path / "module.yaml")
    with pytest.raises(SemanticError) as raised:
        discover_sources(manifest, [pattern])
    assert raised.value.code == "SOURCE_PATTERN"
    assert raised.value.span.source_name == manifest.as_posix()


def test_missing_manifest_and_invalid_explicit_sources(tmp_path):
    with pytest.raises(SemanticError, match="Cannot resolve module manifest"):
        discover_sources(tmp_path / "missing.yaml")
    with pytest.raises(SemanticError, match="Module manifest is not a regular file"):
        discover_sources(tmp_path)
    manifest = make_file(tmp_path / "module.yaml")
    make_file(tmp_path / "wrong.txt")
    (tmp_path / "directory.idl").mkdir()
    for pattern in ("missing.idl", "wrong.txt", "directory.idl"):
        with pytest.raises(SemanticError) as raised:
            discover_sources(manifest, [pattern])
        assert raised.value.code == "SOURCE_PATH"
        assert raised.value.span.source_name == manifest.as_posix()


def test_symlink_aliases_are_deduplicated_and_excluded(tmp_path):
    manifest = make_file(tmp_path / "module.yaml")
    source = make_file(tmp_path / "idl" / "real.idl")
    alias = tmp_path / "idl" / "alias.idl"
    alias.symlink_to(source)
    assert discover_sources(manifest) == (source,)
    assert discover_sources(manifest, excludes=["idl/alias.idl"]) == ()
