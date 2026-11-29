import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule
from polyglue.source_parser import parse_source
from polyglue.source_scope import SourceScope
from polyglue.symbol_table import index_symbols
from polyglue.value_layout_validation import validate_value_layouts


def analyze(tmp_path, source):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    directory = tmp_path / "idl"
    directory.mkdir(exist_ok=True)
    (directory / "main.idl").write_text(source, encoding="utf-8")
    return analyze_sources({("app",): SourceModule(manifest)}, [("app",)])


@pytest.mark.parametrize(
    ("declarations", "chain", "token"),
    [
        ("record Node { next: Node; }", "app.Node -> app.Node", "Node"),
        ("record Node { next: optional<Node>; }", "app.Node -> app.Node", "Node"),
        ("variant Node { Empty; Next: Node; }", "app.Node -> app.Node", "Node"),
        ("record Node { next: Result<void, Node>; }", "app.Node -> app.Node", "Node"),
        ("record Node { next: Result<Node, string>; }", "app.Node -> app.Node", "Node"),
        ("record A { other: B; } variant B { Empty; Next: optional<A>; }", "app.A -> app.B -> app.A", "A"),
    ],
)
def test_recursive_inline_layouts_are_rejected(tmp_path, declarations, chain, token):
    source = "module app; " + declarations
    with pytest.raises(SemanticError, match=chain) as raised:
        analyze(tmp_path, source)
    error = raised.value
    assert error.code == "RECURSIVE_VALUE_LAYOUT"
    assert source[error.span.start_offset : error.span.end_offset] == token
    assert len(error.related) == chain.count(" -> ") - 1


def test_actual_cycle_edges_exclude_unrelated_prefix_and_resolve_file_imports(tmp_path):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    directory = tmp_path / "idl"
    directory.mkdir()
    left = "module app; import app.C as Other; record A { prefix: B; } record B { next: Other; }"
    right = "module app; variant C { Empty; Next: app.B; }"
    (directory / "left.idl").write_text(left, encoding="utf-8")
    (directory / "right.idl").write_text(right, encoding="utf-8")
    with pytest.raises(SemanticError, match="app.B -> app.C -> app.B") as raised:
        analyze_sources({("app",): SourceModule(manifest)}, [("app",)])
    error = raised.value
    assert right[error.span.start_offset : error.span.end_offset] == "app.B"
    assert len(error.related) == 1
    related = error.related[0]
    assert related.source_name.endswith("left.idl")
    assert left[related.start_offset : related.end_offset] == "Other"


def test_collection_and_reference_indirection_and_diamond_are_legal(tmp_path):
    result = analyze(
        tmp_path,
        """module app;
interface Service { load(): Node; }
callback Changed(value: Node): void;
enum State { Ready = 0 }
record Leaf { state: State; }
record Left { item: Leaf; }
record Right { item: Leaf; }
variant Nested { Empty; More: list<Nested>; }
record Node { children: list<Node>; lookup: map<string, Node>; maybe: optional<list<Node>>; service: Service; callbackValue: Changed; weak: WeakRef<Service>; left: Left; right: Right; nested: Nested; numbers: array<int32>; }
record Box<T> { value: T; }
specialize Box<Node> as NodeBox;
record Holder { direct: Box<Node>; alias: NodeBox; }
""",
    )
    assert len(result.symbols) == 11


def test_long_direct_chain_does_not_recurse_and_dependency_names_resolve():
    domain = parse_source("module domain; record Root {}", "domain.idl")
    declarations = [f"record N{index:04d} {{ child: N{index + 1:04d}; }}" for index in range(1499)]
    declarations.extend(["record N1499 { child: Remote.Root; }", "record ZChild { child: N0001; }"])
    app = parse_source("module app; import domain as Remote;\n" + "\n".join(declarations), "app.idl")
    units = (app, domain)
    symbols = index_symbols(units)
    graph = {("app",): {("domain",)}, ("domain",): set()}
    scopes = tuple(SourceScope.from_graph(unit.header, symbols, graph) for unit in units)
    validate_value_layouts(units, scopes)
