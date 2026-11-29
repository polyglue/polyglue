from pathlib import Path

import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_loader import load_source_units
from polyglue.symbol_table import index_symbols


def test_loads_canonical_sorted_sources_once(tmp_path):
    first = tmp_path / "a.idl"
    second = tmp_path / "b.idl"
    first.write_text("module domain; record User {}", encoding="utf-8")
    second.write_text("module domain; record Account {}", encoding="utf-8")
    units = load_source_units({("domain",): [second, first, first]})
    assert [Path(unit.header.span.source_name) for unit in units] == [first, second]
    assert list(index_symbols(units)) == [("domain", "User"), ("domain", "Account")]
    assert load_source_units({("domain",): []}) == ()


@pytest.mark.parametrize("options", [{"max_file_bytes": 0}, {"max_total_bytes": 0}, {"max_depth": 0}, {"max_file_bytes": True}, {"max_total_bytes": 1.5}])
def test_invalid_limits(options):
    with pytest.raises(ValueError, match="positive"):
        load_source_units({("domain",): []}, **options)


def test_missing_path_and_directory(tmp_path):
    for path in (tmp_path / "missing.idl", tmp_path):
        with pytest.raises(SemanticError) as raised:
            load_source_units({("domain",): [path]})
        assert raised.value.code == "SOURCE_PATH"
        assert raised.value.span.source_name == path.as_posix()


def test_read_failure(tmp_path, monkeypatch):
    path = tmp_path / "domain.idl"
    path.write_text("module domain;", encoding="utf-8")

    def deny_read(self, *args, **kwargs):
        raise PermissionError("Denied")

    monkeypatch.setattr(Path, "open", deny_read)
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [path]})
    assert raised.value.code == "SOURCE_READ"
    assert isinstance(raised.value.__cause__, PermissionError)


def test_byte_limits_count_utf8_and_unique_files(tmp_path):
    first = tmp_path / "a.idl"
    second = tmp_path / "b.idl"
    source = 'module domain; const Text: string = "é";'
    raw = source.encode("utf-8")
    first.write_bytes(raw)
    second.write_bytes(raw)
    size = len(raw)
    assert len(load_source_units({("domain",): [first, first]}, max_file_bytes=size, max_total_bytes=size)) == 1
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [first]}, max_file_bytes=size - 1)
    assert raised.value.code == "SOURCE_FILE_LIMIT"
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [second, first]}, max_total_bytes=size * 2 - 1)
    assert raised.value.code == "SOURCE_TOTAL_LIMIT"
    assert raised.value.span.source_name == second.as_posix()


def test_invalid_utf8_and_case_sensitive_module_identity(tmp_path):
    path = tmp_path / "a.idl"
    path.write_bytes(b"module domain; //\xff")
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [path]})
    assert raised.value.code == "SOURCE_ENCODING"
    path.write_text("// Header\nmodule Domain;", encoding="utf-8")
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [path]})
    assert raised.value.code == "MODULE_NAME_MISMATCH"
    assert raised.value.span.line == 2
    assert str(raised.value) == "Expected module domain, found Domain"


def test_invalid_syntax_and_nesting_are_not_swallowed(tmp_path):
    path = tmp_path / "a.idl"
    path.write_text("module domain; record A {", encoding="utf-8")
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [path]})
    assert raised.value.code == "IDL_SYNTAX"
    assert raised.value.span.source_name == path.as_posix()
    assert raised.value.span.column == len("module domain; record A {") + 1
    path.write_text("module domain;\n?", encoding="utf-8")
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [path]})
    assert raised.value.code == "IDL_SYNTAX"
    assert raised.value.span.line == 2
    assert raised.value.span.column == 1
    path.write_text("module domain;\nrecord ;", encoding="utf-8")
    with pytest.raises(SemanticError) as raised:
        load_source_units({("domain",): [path]})
    assert raised.value.code == "IDL_SYNTAX"
    assert raised.value.span.line == 2
    assert raised.value.span.column == 8
    path.write_text("module domain; record A { x: list<int32>; }", encoding="utf-8")
    with pytest.raises(ValueError, match="nesting limit"):
        load_source_units({("domain",): [path]}, max_depth=1)


def test_cumulative_budget_across_modules_and_conflicting_owners(tmp_path):
    first = tmp_path / "a.idl"
    second = tmp_path / "b.idl"
    first.write_text("module alpha;", encoding="utf-8")
    second.write_text("module beta;", encoding="utf-8")
    sources = {("beta",): [second], ("alpha",): [first]}
    size = first.stat().st_size + second.stat().st_size
    assert [unit.header.name for unit in load_source_units(sources, max_total_bytes=size)] == [("alpha",), ("beta",)]
    with pytest.raises(SemanticError) as raised:
        load_source_units(sources, max_total_bytes=size - 1)
    assert raised.value.code == "SOURCE_TOTAL_LIMIT"
    with pytest.raises(SemanticError) as raised:
        load_source_units({("beta",): [first], ("alpha",): [first]})
    assert raised.value.code == "SOURCE_OWNER_CONFLICT"
    assert raised.value.span.source_name == first.as_posix()
