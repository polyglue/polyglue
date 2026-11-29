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


@pytest.mark.parametrize("methods", [
    "find(): int32; find(): string;",
    "find(first: int32): void; find(second: int32): void;",
    "find(x: int32): void; async find(x: int32): void;",
    "static find(): int32; static async find(): string;",
    "find(x: list<optional<Box<int32>>>): void; find(y: list<optional<Box<int32>>>): void;",
])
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


def test_distinct_logical_signatures_are_allowed_and_aliases_are_deferred(tmp_path):
    domain = make_module(tmp_path, "domain", "record User {}")
    app = make_module(tmp_path, "app", '''record User {}
record Box<T> { value: T; }
specialize Box<int32> as IntBox;
interface Service {
    find(): void;
    static find(): void;
    find(x: User): void;
    find(x: domain.User): void;
    find(x: int32, y: string): void;
    find(x: string, y: int32): void;
    find(x: Box<int32>): void;
    find(x: Box<string>): void;
    find(x: IntBox): void;
    other(x: User): void;
}
''', [("domain",)])
    assert len(analyze_sources({("app",): app, ("domain",): domain}, [("app",)]).symbols) == 5
