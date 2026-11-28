from pathlib import Path

import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule
from polyglue.source_parser import parse_source
from polyglue.source_scope import SourceScope
from polyglue.symbol_table import index_symbols
from polyglue.type_validation import validate_declaration_types


def validate(source: str) -> None:
    unit = parse_source("module app; " + source, "app.idl")
    domain = parse_source("module domain; record Page<T> { value: T; } enum State { Ready = 0 }", "domain.idl")
    symbols = index_symbols([unit, domain])
    graph = {("app",): {("domain",)}, ("domain",): set()}
    scope = SourceScope.from_graph(unit.header, symbols, graph)
    for declaration in unit.declarations:
        validate_declaration_types(declaration, scope)


def test_valid_names_and_arity_in_all_declaration_bodies():
    validate('''import domain.Page as RemotePage; import domain as model;
        record Pair<T, U> { left: T; right: list<U>; }
        private record Hidden {}
        private record Local { hidden: Hidden; }
        enum State { Ready = 0 }
        flags Bits { First = 1 }
        variant Value { None; Some: RemotePage<model.State>; }
        interface Base {}
        interface Service : Base { async find(value: Pair<int32, string>): optional<Value>; }
        callback Changed(value: Value): void;
        const Count: int32 = 5;
        specialize domain.Page<model.State> as StatePage;
        record Container { page: StatePage; }
    ''')


@pytest.mark.parametrize(("source", "code"), [
    ("record A<T, T> {}", "GENERIC_PARAMETER_CONFLICT"),
    ("import domain.Page as T; record A<T> {}", "GENERIC_PARAMETER_CONFLICT"),
    ("record T {} record A<T> {}", "GENERIC_PARAMETER_CONFLICT"),
    ("record A { a: Missing; }", "UNKNOWN_SYMBOL"),
    ("record A { a: list; }", "TYPE_ARITY"),
    ("record A { a: int32<string>; }", "TYPE_ARITY"),
    ("record A<T> { a: T<int32>; }", "TYPE_ARITY"),
    ("record A { a: domain.Page; }", "TYPE_ARITY"),
    ("record A { a: domain.Page<int32, string>; }", "TYPE_ARITY"),
    ("const Value: int32 = 1; record A { a: Value; }", "INVALID_TYPE_REFERENCE"),
    ("private record Hidden {} record A { a: list<Hidden>; }", "PRIVATE_SIGNATURE_TYPE"),
    ("record A {} interface B : A {}", "INVALID_BASE_TYPE"),
    ("interface A {} specialize A<int32> as Alias;", "TYPE_ARITY"),
])
def test_invalid_references(source, code):
    with pytest.raises(SemanticError) as raised:
        validate(source)
    assert raised.value.code == code
    assert raised.value.span.source_name == "app.idl"


def test_frontend_rejects_unknown_nested_type_in_real_file(tmp_path: Path):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    (tmp_path / "idl").mkdir()
    source = tmp_path / "idl" / "app.idl"
    source.write_text("module app; record A { x: list<Unknown>; }", encoding="utf-8")
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): SourceModule(manifest)}, [("app",)])
    assert raised.value.code == "UNKNOWN_SYMBOL"
    assert raised.value.span.source_name == source.as_posix()
