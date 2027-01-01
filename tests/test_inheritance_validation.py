import pytest

from polyglue.inheritance_validation import validate_interface_inheritance
from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule
from polyglue.source_parser import parse_source
from polyglue.source_scope import SourceScope
from polyglue.source_unit import SourceUnit
from polyglue.symbol_table import index_symbols


def validate(units: tuple[SourceUnit, ...], graph: dict[tuple[str, ...], set[tuple[str, ...]]]) -> None:
    symbols = index_symbols(units)
    scopes = tuple(SourceScope.from_graph(source.header, symbols, graph) for source in units)
    validate_interface_inheritance(units, scopes)


def test_self_inheritance():
    source = parse_source("\ninterface A : A {}", "self.idl", ("app",))
    with pytest.raises(SemanticError, match="app.A -> app.A") as raised:
        validate((source,), {("app",): set()})
    assert raised.value.code == "INHERITANCE_CYCLE"
    assert raised.value.span == source.declarations[0].body.base.span
    assert raised.value.related == ()


def test_cycle_across_files_uses_resolved_names_and_actual_cycle_spans():
    left = parse_source("import app.C as Other;\ninterface A : B {}\ninterface B : Other {}", "left.idl", ("app",))
    right = parse_source("\ninterface C : app.B {}", "right.idl", ("app",))
    for sources in ((left, right), (right, left)):
        with pytest.raises(SemanticError, match="app.B -> app.C -> app.B") as raised:
            validate(sources, {("app",): set()})
        assert raised.value.span == right.declarations[0].body.base.span
        assert raised.value.related == (left.declarations[1].body.base.span,)


def test_valid_deep_chain_and_shared_base_across_modules():
    domain = parse_source("interface Root { ping(): void; }", "base.idl", ("domain",))
    declarations = [f"interface N{index:04d} : N{index + 1:04d} {{}}" for index in range(1499)]
    declarations.extend(["interface N1499 : Remote.Root {}", "interface ZChild : N0001 {}", "record Value {}"])
    source = parse_source("import domain as Remote;\n" + "\n".join(declarations), "app.idl", ("app",))
    validate((source, domain), {("app",): {("domain",)}, ("domain",): set()})


def test_frontend_rejects_cycle_in_source_files(tmp_path):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    directory = tmp_path / "idl"
    directory.mkdir()
    (directory / "a.idl").write_text("interface A : B {}", encoding="utf-8")
    (directory / "b.idl").write_text("interface B : A {}", encoding="utf-8")
    modules = {("app",): SourceModule(manifest)}
    with pytest.raises(SemanticError, match="app.A -> app.B -> app.A") as raised:
        analyze_sources(modules, [("app",)])
    assert raised.value.code == "INHERITANCE_CYCLE"
    assert raised.value.span.source_name.endswith("b.idl")
    assert raised.value.related[0].source_name.endswith("a.idl")
    (directory / "b.idl").write_text("interface B { ping(): void; }", encoding="utf-8")
    assert len(analyze_sources(modules, [("app",)]).symbols) == 2


@pytest.mark.parametrize(("source", "code"), [("interface Empty {}", "EMPTY_INTERFACE"), ("private interface Base { ping(): void; } interface Child : Base {}", "PRIVATE_SIGNATURE_TYPE"), ("interface Helpers { static ping(): void; } interface Child : Helpers { run(): void; }", "INVALID_STATIC_BASE")])
def test_rejects_invalid_instance_contracts(source, code):
    unit = parse_source(source, "app.idl", ("app",))

    with pytest.raises(SemanticError) as raised:
        validate((unit,), {("app",): set()})

    assert raised.value.code == code
    assert raised.value.span.source_name == "app.idl"


def test_frontend_keeps_inherited_instance_capabilities_with_only_local_static_operations(tmp_path):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    source = tmp_path / "app.idl"
    source.write_text("interface A { ping(): void; } interface B : A +cpp { static make(): B; } interface C : B {} record Holder { value: WeakRef<C>; }", encoding="utf-8")
    modules = {("app",): SourceModule(manifest, sources=("app.idl",))}

    assert len(analyze_sources(modules, [("app",)]).symbols) == 4


def analyze(tmp_path, source: str):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    (tmp_path / "app.idl").write_text(source, encoding="utf-8")
    module = SourceModule(manifest, sources=("app.idl",))
    return analyze_sources({("app",): module}, [("app",)])


@pytest.mark.parametrize("child", ["load(id: int32): string;", "async load(id: int32): int32;"])
def test_redeclared_inherited_operation_with_a_different_contract_fails_with_both_spans(tmp_path, child):
    source = f"interface Base {{ load(id: int32): int32; }}\ninterface Child : Base {{ {child} }}"

    with pytest.raises(SemanticError, match="Redeclared inherited operation has a different contract: app.Child.load") as raised:
        analyze(tmp_path, source)

    assert raised.value.code == "INHERITED_OPERATION_CONFLICT"
    assert (raised.value.span.line, raised.value.related[0].line) == (2, 1)


def test_matching_redeclarations_keep_the_declaring_operation_and_overloads_stay_distinct(tmp_path):
    source = "record Box<T> { item: T; } specialize Box<int32> as IntBox;\ninterface Base { load(id: int32): int32; wrap(value: Box<int32>): void; }\ninterface Child : Base { load(id: int32): int32; load(name: string): int32; wrap(value: IntBox): void; }\ninterface Leaf : Child { close(): void; }"
    operations = analyze(tmp_path, source).operations
    leaf = [(operation.declaring[-1], operation.name, len(operation.arguments)) for operation in operations[("app", "Leaf")]]

    assert leaf == [("Base", "load", 1), ("Base", "wrap", 1), ("Child", "load", 1), ("Leaf", "close", 0)]
    assert operations[("app", "Child")][0] is operations[("app", "Base")][0]
    assert [operation.name for operation in operations[("app", "Base")]] == ["load", "wrap"]
