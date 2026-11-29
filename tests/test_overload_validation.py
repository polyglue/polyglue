import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule


def make_module(root, name, source, dependencies=()):
    directory = root / name
    (directory / "idl").mkdir(parents=True)
    manifest = directory / "module.yaml"
    manifest.write_text("module: {name: " + name + "}", encoding="utf-8")
    (directory / "idl" / "main.idl").write_text("module " + name + ";\n" + source, encoding="utf-8")
    return SourceModule(manifest, frozenset(dependencies))


@pytest.mark.parametrize(
    "methods", ["find(): int32; find(): string;", "find(first: int32): void; find(second: int32): void;", "find(x: int32): void; async find(x: int32): void;", "static find(): int32; static async find(): string;", "find(x: list<optional<Box<int32>>>): void; find(y: list<optional<Box<int32>>>): void;"]
)
def test_duplicate_logical_overloads_ignore_names_returns_and_async(tmp_path, methods):
    source = f"record Box<T> {{ item: T; }} interface Service {{ {methods} }}"
    app = make_module(tmp_path, "app", source)
    with pytest.raises(SemanticError, match="Duplicate logical operation signature: app.Service.find") as raised:
        analyze_sources({("app",): app}, [("app",)])
    error = raised.value
    assert error.code == "DUPLICATE_OPERATION"
    assert len(error.related) == 1
    assert error.span.start_offset > error.related[0].start_offset
    assert error.span.source_name == error.related[0].source_name


def test_imported_spellings_share_logical_signature(tmp_path):
    domain = make_module(tmp_path, "domain", "record User {}")
    app = make_module(tmp_path, "app", "import domain.User as Account; import domain as model; interface Service { find(x: Account): void; find(y: model.User): void; }", [("domain",)])
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app, ("domain",): domain}, [("app",)])
    assert raised.value.code == "DUPLICATE_OPERATION"


def test_distinct_logical_signatures_are_allowed(tmp_path):
    domain = make_module(tmp_path, "domain", "record User {}")
    app = make_module(
        tmp_path,
        "app",
        """record User {}
record Box<T> { value: T; }
specialize Box<int32> as IntBox;
interface Service {
    find(): void;
    static find(): void;
    find(x: User): void;
    find(x: domain.User): void;
    find(x: int32, y: string): void;
    find(x: string, y: int32): void;
    find(x: Box<string>): void;
    find(x: IntBox): void;
    other(x: User): void;
}
""",
        [("domain",)],
    )
    assert len(analyze_sources({("app",): app, ("domain",): domain}, [("app",)]).symbols) == 5


def test_imported_nested_specialization_uses_the_defining_file_scope(tmp_path):
    model = make_module(tmp_path, "model", "record Item {} record Box<T> { value: T; }")
    domain = make_module(tmp_path, "domain", "import model.{Item, Box}; specialize Box<Item> as ItemBox; specialize Box<ItemBox> as Outer;", [("model",)])
    app = make_module(tmp_path, "app", "import domain.Outer; record Item {} interface Service { find(x: list<Outer>): void; find(x: list<model.Box<model.Box<model.Item>>>): void; }", [("domain",)])

    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app, ("domain",): domain, ("model",): model}, [("app",)])

    assert raised.value.code == "DUPLICATE_OPERATION"
    assert len(raised.value.related) == 1


def test_rejects_mutually_recursive_specialization_aliases(tmp_path):
    source = "record Box<T> { item: T; } specialize Box<B> as A; specialize Box<C> as B; specialize Box<A> as C;"
    app = make_module(tmp_path, "app", source)

    with pytest.raises(SemanticError, match="app.A -> app.B -> app.C -> app.A") as raised:
        analyze_sources({("app",): app}, [("app",)])

    assert raised.value.code == "SPECIALIZATION_CYCLE"
    assert len(raised.value.related) == 2


def test_rejects_exponential_specialization_expansion_before_resolving_signatures(tmp_path):
    aliases = [f"specialize Pair<A{index - 1}, A{index - 1}> as A{index};" for index in range(1, 21)]
    source = "record Pair<T, U> { left: T; right: U; } specialize Pair<int32, int32> as A0;\n" + "\n".join(aliases)
    app = make_module(tmp_path, "app", source)

    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app}, [("app",)])

    assert raised.value.code == "SPECIALIZATION_LIMIT"
