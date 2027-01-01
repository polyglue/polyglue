import pytest

from polyglue.compiler_limits import CompilerLimits
from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule


def make_module(root, name, source, dependencies=()):
    directory = root / name
    (directory / "idl").mkdir(parents=True)
    manifest = directory / "module.yaml"
    manifest.write_text("module: {name: " + name + "}", encoding="utf-8")
    (directory / "idl" / "main.idl").write_text(source, encoding="utf-8")
    return SourceModule(manifest, frozenset(dependencies))


@pytest.mark.parametrize(
    ("source", "code", "chain"),
    [
        ("record Page<T> { items: list<T>; } interface Store { load(view: Page<DataView>): void; }", "INVALID_VALUE_POSITION", "app.Page<DataView>"),
        ("record Box<T> { item: T; } record Holder { box: Box<void>; }", "INVALID_VALUE_POSITION", "app.Box<void>"),
        ("record Box<T> { item: T; } record Outer<T> { inner: Box<T>; } record Holder { outer: Outer<DataView>; }", "INVALID_VALUE_POSITION", "app.Outer<DataView> -> app.Box<DataView>"),
        ("record Numbers<T> { values: array<T>; } specialize Numbers<string> as Texts;", "INVALID_ARRAY_ELEMENT", "app.Numbers<string>"),
        ("record Keys<T> { values: map<T, int32>; } record Holder { keys: Keys<float64>; }", "INVALID_KEY_TYPE", "app.Keys<float64>"),
        ("record Maybe<T> { value: optional<T>; } record Holder { maybe: Maybe<optional<int32>>; }", "INVALID_VALUE_POSITION", "app.Maybe<optional<int32>>"),
    ],
)
def test_illegal_positions_after_substitution_report_the_expansion_chain(tmp_path, source, code, chain):
    app = make_module(tmp_path, "app", source)

    with pytest.raises(SemanticError, match=f"expansion chain: {chain}") as raised:
        analyze_sources({("app",): app}, [("app",)])

    assert raised.value.code == code


def test_legal_instances_are_recorded_once_with_their_canonical_names(tmp_path):
    source = "record Box<T> { item: T; } record Pair<T, U> { left: Box<T>; right: list<U>; } specialize Box<int32> as IntBox; record Holder { pair: Pair<IntBox, string>; boxes: list<Box<int32>>; }"
    app = make_module(tmp_path, "app", source)
    instances = analyze_sources({("app",): app}, [("app",)]).instances

    assert list(instances) == ["app.Box<app.Box<int32>>", "app.Box<int32>", "app.Pair<app.Box<int32>, string>"]
    assert (instances["app.Box<int32>"].owner, instances["app.Box<int32>"].explicit) == (("app",), True)
    assert instances["app.Pair<app.Box<int32>, string>"].definition == ("app", "Pair")


def test_owner_is_the_unique_nearest_module_or_an_explicit_specialization(tmp_path):
    modules = {
        ("common",): make_module(tmp_path, "common", "record Page<T> { items: list<T>; }"),
        ("domain",): make_module(tmp_path, "domain", "record User { id: int64; }", [("common",)]),
        ("repository",): make_module(tmp_path, "repository", "import common.Page; import domain.User; interface Users { page(): Page<User>; }", [("common",), ("domain",)]),
        ("network",): make_module(tmp_path, "network", "import common.Page; import domain.User; interface Feed { latest(): Page<User>; }", [("common",), ("domain",)]),
    }
    # The only use owns the instance, so the domain module, which never uses it, still generates the same output on its own.
    instance = analyze_sources(modules, [("repository",)]).instances["common.Page<domain.User>"]
    assert (instance.owner, instance.explicit) == (("repository",), False)

    with pytest.raises(SemanticError, match="No unique module owns common.Page<domain.User>. Uses in network, repository compete") as raised:
        analyze_sources(modules, [("repository",), ("network",)])

    assert raised.value.code == "GENERIC_OWNER" and len(raised.value.related) == 1

    repository = tmp_path / "repository/idl/main.idl"
    repository.write_text(repository.read_text(encoding="utf-8") + " specialize Page<User> as UserPage;", encoding="utf-8")
    instance = analyze_sources(modules, [("repository",)]).instances["common.Page<domain.User>"]
    assert (instance.owner, instance.explicit) == (("repository",), True)

    # The network module does not depend on the repository module, so it could not use the instance the repository owns.
    with pytest.raises(SemanticError, match="repository specializes common.Page<domain.User>, but network uses it without depending on repository") as stranded:
        analyze_sources(modules, [("repository",), ("network",)])

    assert stranded.value.code == "GENERIC_OWNER" and len(stranded.value.related) == 1

    network = tmp_path / "network/idl/main.idl"
    network.write_text(network.read_text(encoding="utf-8") + " specialize Page<User> as LatestPage;", encoding="utf-8")
    with pytest.raises(SemanticError, match="Several modules specialize common.Page<domain.User>: network and repository"):
        analyze_sources(modules, [("repository",), ("network",)])


def test_unbounded_expansion_stops_at_the_depth_limit(tmp_path):
    app = make_module(tmp_path, "app", "record Node<T> { next: list<Node<list<T>>>; } record Root { node: Node<int32>; }")

    with pytest.raises(SemanticError, match="Generic expansion exceeds the depth limit of 4: app.Node<int32> -> app.Node<list<int32>>") as raised:
        analyze_sources({("app",): app}, [("app",)], CompilerLimits(max_specialization_depth=4))

    assert raised.value.code == "SPECIALIZATION_LIMIT"


def test_a_type_that_doubles_at_every_level_fails_before_it_is_built(tmp_path):
    app = make_module(tmp_path, "app", "record Node<T> { next: list<Node<Result<T, T>>>; } record Root { node: Node<int32>; }")

    with pytest.raises(SemanticError, match="with its aliases and type arguments expanded.* .expansion chain: app.Node<int32> -> app.Node<Result<int32, int32>>") as raised:
        analyze_sources({("app",): app}, [("app",)])

    assert raised.value.code == "TYPE_LIMIT"
    assert raised.value.span.column == 24


@pytest.mark.parametrize("source", ["record Root { value: TYPE; }", "record Open<T> { item: T; value: TYPE; }", "record Box<T> { item: T; } specialize Box<TYPE> as Deep;"])
def test_a_type_nests_at_most_sixteen_levels(tmp_path, source):
    def nested(levels: int) -> str:
        return source.replace("TYPE", "list<" * levels + "int32" + ">" * levels)

    levels = 14 if "Box<TYPE>" in source else 15
    analyze_sources({("app",): make_module(tmp_path / "legal", "app", nested(levels))}, [("app",)])

    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): make_module(tmp_path / "deep", "app", nested(levels + 1))}, [("app",)])

    assert raised.value.code == "TYPE_LIMIT"


# The instance inside a shared one belongs to the module every use reaches, not to the first module that expands it.
@pytest.mark.parametrize(("base", "edges", "owner"), [(" specialize Page<int32> as IntPage;", ("base",), "base"), ("", ("base", "shop"), "shop")])
def test_a_nested_instance_has_the_owner_of_the_instance_that_holds_it(tmp_path, base, edges, owner):
    use = "import base.Page; interface Reader { read(): Page<int32>; }"
    modules = {("base",): make_module(tmp_path, "base", f"record Cell<T> {{ value: T; }} record Page<T> {{ cells: list<Cell<T>>; }}{base}"), ("shop",): make_module(tmp_path, "shop", use, [("base",)]), ("tools",): make_module(tmp_path, "tools", use, [(name,) for name in edges])}
    instances = analyze_sources(modules, [("shop",), ("tools",)]).instances

    assert {name: instance.owner for name, instance in instances.items()} == {"base.Cell<int32>": (owner,), "base.Page<int32>": (owner,)}
