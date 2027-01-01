import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule
from polyglue.value_references import bind_value_references


def make_module(root, name, source, dependencies=()):
    directory = root / name
    (directory / "idl").mkdir(parents=True)
    manifest = directory / "module.yaml"
    manifest.write_text("module: {name: " + name + "}", encoding="utf-8")
    (directory / "idl" / "main.idl").write_text(source, encoding="utf-8")
    return SourceModule(manifest, frozenset(dependencies))


def test_reference_types_use_resolved_names_and_exact_optional_payloads(tmp_path):
    domain = make_module(
        tmp_path,
        "domain",
        """enum State { Ready = 1 }
flags Bits { Read = 1 }
const StateValue: State = State.Ready;
const States: list<State> = [StateValue];
const Number: int32 = 1;
const Maybe: optional<int32> = null;
""",
    )
    app = make_module(
        tmp_path,
        "app",
        """import domain.State as S; import domain as model;
const Same: S = model.StateValue;
const Items: list<S> = model.States;
const WithPresence: optional<int32> = model.Number;
const WithAbsence: optional<int32> = model.Maybe;
const Flags: optional<model.Bits> = model.Bits.Read;
const Values: map<S, optional<int32>> = {S.Ready: model.Number};
record Defaults { values: list<S> = [model.StateValue]; number: optional<int32> = model.Number; absent: optional<int32> = null; }
""",
        [("domain",)],
    )
    result = analyze_sources({("app",): app, ("domain",): domain}, [("app",)])
    assert len(bind_value_references(result.units, result.scopes)) == 11


@pytest.mark.parametrize(
    "source",
    [
        "const X: int8 = 1; const Y: int32 = X;",
        "const X: int32 = 1; const Y: bool = X;",
        "const X: optional<int32> = null; const Y: int32 = X;",
        "const X: optional<int32> = null; const Y: optional<string> = X;",
        "const X: list<int32> = [1]; const Y: list<uint32> = X;",
        "const X: list<int32> = [1]; const Y: array<int32> = X;",
        "const X: list<int32> = [1]; const Y: list<optional<int32>> = X;",
        'const X: int32 = 1; const Y: map<string, list<bool>> = {"key": [X]};',
        "const X: int32 = 1; const Y: map<string, int32> = {X: 1};",
        "const X: int32 = 1; const Y: set<bool> = [X];",
        "const X: bool = true; record R { value: int32 = X; }",
        "enum E { A = 1 } const X: int32 = E.A;",
        "enum E { A = 1 } enum F { A = 1 } const X: F = E.A;",
        "enum E { A = 1 } const X: E = E.A; const Y: int32 = X;",
        "flags F { A = 1 } enum E { A = 1 } const X: E = F.A;",
    ],
)
def test_incompatible_references_report_value_and_type_locations(tmp_path, source):
    app = make_module(tmp_path, "app", source)
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app}, [("app",)])
    assert raised.value.code == "REFERENCE_TYPE_MISMATCH"
    assert raised.value.span.line == 1
    assert len(raised.value.related) == 2
    assert all(span.source_name == raised.value.span.source_name for span in raised.value.related)


def test_same_spelling_in_distinct_modules_is_not_same_type(tmp_path):
    domain = make_module(tmp_path, "domain", "enum State { Ready = 1 } const X: State = State.Ready;")
    app = make_module(tmp_path, "app", "enum State { Ready = 1 } const Y: State = domain.X;", [("domain",)])
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app, ("domain",): domain}, [("app",)])
    assert raised.value.code == "REFERENCE_TYPE_MISMATCH"
    assert raised.value.related[1].source_name.endswith("domain/idl/main.idl")


def test_equivalent_specialization_references_with_open_generic_defaults(tmp_path):
    app = make_module(
        tmp_path,
        "app",
        """const X: int32 = 1;
record Box<T> { value: T = X; }
specialize Box<int32> as NumberBox;
const A: list<NumberBox> = [];
const B: list<Box<int32>> = A;
const C: list<NumberBox> = B;
""",
    )
    result = analyze_sources({("app",): app}, [("app",)])
    assert len(bind_value_references(result.units, result.scopes)) == 3


def test_rejects_reference_between_distinct_concrete_specializations(tmp_path):
    app = make_module(tmp_path, "app", "record Box<T> { value: T; } specialize Box<int32> as NumberBox; const A: list<NumberBox> = []; const B: list<Box<string>> = A;")

    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app}, [("app",)])

    assert raised.value.code == "REFERENCE_TYPE_MISMATCH"


def test_reference_types_are_compared_at_every_level(tmp_path):
    depth = 15
    expected = "list<" * depth + "int32" + ">" * depth
    app = make_module(tmp_path, "app", f"const X: {expected} = []; const Y: {expected} = X;")
    result = analyze_sources({("app",): app}, [("app",)])
    assert len(bind_value_references(result.units, result.scopes)) == 1
