from pathlib import Path

import pytest

from polyglue.inheritance_validation import validate_interface_inheritance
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
    domain_scope = SourceScope.from_graph(domain.header, symbols, graph)
    static_interfaces = validate_interface_inheritance((unit, domain), (scope, domain_scope))

    for declaration in unit.declarations:
        validate_declaration_types(declaration, scope, static_interfaces)


def test_valid_names_and_arity_in_all_declaration_bodies():
    validate("""import domain.Page as RemotePage; import domain as model;
        record Pair<T, U> { left: T; right: list<U>; }
        private record Hidden {}
        private record Local { hidden: Hidden; }
        enum State { Ready = 0 }
        flags Bits { First = 1 }
        variant Value { None; Some: RemotePage<model.State>; }
        interface Base { ping(): void; }
        interface Service : Base { async find(value: Pair<int32, string>): optional<Value>; }
        callback Changed(value: Value): void;
        const Count: int32 = 5;
        specialize domain.Page<model.State> as StatePage;
        record Container { page: StatePage; }
    """)


@pytest.mark.parametrize(
    ("source", "code"),
    [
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
        ("interface A { ping(): void; } specialize A<int32> as Alias;", "TYPE_ARITY"),
    ],
)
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


def test_legal_value_positions_and_deferred_generic_arguments():
    validate("""enum Key { First = 0 }
        interface Service { ping(): void; }
        record Items<T> { value: array<T>; }
        record Value { nested: optional<list<optional<string>>>; mapValue: map<Key, string>; ids: set<uuid>; data: array<bool>; ref: WeakRef<Service>; outcome: Result<void, string>; }
        callback Sync(input: DataView, output: MutableDataView): void;
        interface Reader { read(input: DataView): Stream<Value>; async readAsync(): Result<void, string>; }
        record Wrapper<T> { value: Result<T, string>; }
        specialize Wrapper<void> as Outcome;
        record Holder { values: Items<int32>; outcome: Outcome; }
    """)


@pytest.mark.parametrize(
    ("source", "code"),
    [
        ("record A { x: void; }", "INVALID_VALUE_POSITION"),
        ("variant A { X: list<void>; }", "INVALID_VALUE_POSITION"),
        ("interface A { read(x: optional<DataView>): void; }", "INVALID_VALUE_POSITION"),
        ("interface A { async read(x: MutableDataView): void; }", "INVALID_VALUE_POSITION"),
        ("callback A(): DataView;", "INVALID_VALUE_POSITION"),
        ("callback A(x: Stream<string>): void;", "INVALID_VALUE_POSITION"),
        ("interface A { read(): optional<Stream<int32>>; }", "INVALID_VALUE_POSITION"),
        ("record A { x: optional<optional<int32>>; }", "INVALID_VALUE_POSITION"),
        ("record A { x: Result<string, void>; }", "INVALID_VALUE_POSITION"),
        ("record A { x: array<string>; }", "INVALID_ARRAY_ELEMENT"),
        ("enum E { X = 0 } record A { x: array<E>; }", "INVALID_ARRAY_ELEMENT"),
        ("record A { x: map<float32, int32>; }", "INVALID_KEY_TYPE"),
        ("record K {} record A { x: set<K>; }", "INVALID_KEY_TYPE"),
        ("flags K { A = 1 } record A { x: map<K, string>; }", "INVALID_KEY_TYPE"),
        ("record A { x: WeakRef<int32>; }", "INVALID_WEAK_TARGET"),
        ("record B {} record A { x: WeakRef<B>; }", "INVALID_WEAK_TARGET"),
    ],
)
def test_invalid_value_positions(source, code):
    with pytest.raises(SemanticError) as raised:
        validate(source)
    assert raised.value.code == code
    assert raised.value.span.source_name == "app.idl"


@pytest.mark.parametrize("usage", ["record Holder { value: optional<Helpers>; }", "callback Handler(reference: WeakRef<Helpers>): void;", "interface Factory { static make(): Helpers; }"])
def test_rejects_static_interface_values_in_direct_and_nested_positions(usage):
    with pytest.raises(SemanticError, match="app.Helpers cannot be used as a value") as raised:
        validate(f"interface Helpers {{ static ping(): void; }} {usage}")

    assert raised.value.code == "INVALID_STATIC_VALUE"
    assert len(raised.value.related) == 1
