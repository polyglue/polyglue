import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule
from polyglue.value_reference import ValueReference
from polyglue.value_references import bind_value_references


def make_module(root, name, source, dependencies=()):
    directory = root / name
    (directory / "idl").mkdir(parents=True)
    manifest = directory / "module.yaml"
    manifest.write_text("module: {name: " + name + "}", encoding="utf-8")
    (directory / "idl" / "main.idl").write_text(source, encoding="utf-8")
    return SourceModule(manifest, frozenset(dependencies))


def test_bind_forward_and_imported_references(tmp_path):
    domain = make_module(tmp_path, "domain", "const Count: int32 = 2; enum State { Ready = 1 } flags Bits { Read = 1 }")
    app = make_module(
        tmp_path,
        "app",
        """import domain.Count as Remote; import domain.State as S; import domain as model;
const A: int32 = B;
const B: int32 = Remote;
const C: list<int32> = [A, B, domain.Count];
const D: S = S.Ready;
const E: model.Bits = model.Bits.Read;
record R { value: int32 = model.Count; }
""",
        [("domain",)],
    )
    result = analyze_sources({("app",): app, ("domain",): domain}, [("app",)])
    references = bind_value_references(result.units, result.scopes)
    assert list(references.values()) == [
        ValueReference(("app", "B")),
        ValueReference(("domain", "Count")),
        ValueReference(("app", "A")),
        ValueReference(("app", "B")),
        ValueReference(("domain", "Count")),
        ValueReference(("domain", "State"), "Ready"),
        ValueReference(("domain", "Bits"), "Read"),
        ValueReference(("domain", "Count")),
    ]
    with pytest.raises(TypeError):
        references[next(iter(references))] = ValueReference(("other",))


@pytest.mark.parametrize(
    ("source", "code"),
    [
        ("const A: int32 = Missing;", "UNKNOWN_SYMBOL"),
        ("record R {} const A: int32 = R;", "INVALID_VALUE_REFERENCE"),
        ("record R {} const A: int32 = R.X;", "UNKNOWN_MODULE"),
        ("enum E { X = 0 } const A: E = E.Unknown;", "UNKNOWN_ENUM_MEMBER"),
        ("const A: int32 = A;", "CONSTANT_CYCLE"),
        ("const A: int32 = B; const B: int32 = A;", "CONSTANT_CYCLE"),
        ("const A: list<int32> = [B]; const B: int32 = A;", "CONSTANT_CYCLE"),
    ],
)
def test_invalid_references_and_cycles(tmp_path, source, code):
    app = make_module(tmp_path, "app", source)
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app}, [("app",)])
    assert raised.value.code == code
    assert raised.value.span.line == 1


def test_private_imported_member_is_inaccessible(tmp_path):
    domain = make_module(tmp_path, "domain", "private enum E { X = 0 }")
    app = make_module(tmp_path, "app", "const A: int32 = domain.E.X;", [("domain",)])
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app, ("domain",): domain}, [("app",)])
    assert raised.value.code == "PRIVATE_SYMBOL"


def test_long_constant_chain_is_iterative(tmp_path):
    source = "".join(f"const C{i}: int32 = C{i + 1};\n" for i in range(1200)) + "const C1200: int32 = 1;"
    app = make_module(tmp_path, "app", source)
    result = analyze_sources({("app",): app}, [("app",)])
    assert len(bind_value_references(result.units, result.scopes)) == 1200


def test_module_member_ambiguity(tmp_path):
    domain = make_module(tmp_path, "domain", "enum E { X = 0 }")
    nested = make_module(tmp_path, "domain.E", "const X: int32 = 1;")
    app = make_module(tmp_path, "app", "const A: int32 = domain.E.X;", [("domain",), ("domain", "E")])
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app, ("domain",): domain, ("domain", "E"): nested}, [("app",)])
    assert raised.value.code == "AMBIGUOUS_VALUE_REFERENCE"


def test_ambiguous_module_alias_reference(tmp_path):
    domain = make_module(tmp_path, "domain", "const X: int32 = 1;")
    other = make_module(tmp_path, "other", "const X: int32 = 2;")
    app = make_module(tmp_path, "app", "import domain as other; const A: int32 = other.X;", [("domain",), ("other",)])
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app, ("domain",): domain, ("other",): other}, [("app",)])
    assert raised.value.code == "AMBIGUOUS_REFERENCE"
