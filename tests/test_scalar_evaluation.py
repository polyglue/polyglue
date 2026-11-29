from dataclasses import FrozenInstanceError

import pytest

from polyglue.scalar_value import ScalarValue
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


def test_scalar_values_are_immutable_exact_and_resolved(tmp_path):
    domain = make_module(
        tmp_path,
        "domain",
        """enum State { Ready = -1 }
flags Bits { High = 2147483648 }
const Value: uint64 = 18446744073709551615;
const StateValue: State = State.Ready;
""",
    )
    app = make_module(
        tmp_path,
        "app",
        r"""import domain.State as S; import domain as model;
const Forward: uint64 = Later;
const Later: uint64 = model.Value;
const Float: float32 = 1.00000005960464477539062500000001;
const NegativeZero: float64 = -0.0;
const Text: string = "é\u0000";
const EnumValue: S = model.StateValue;
const FlagsValue: model.Bits = model.Bits.High;
const Present: optional<uint64> = Forward;
const Absent: optional<S> = null;
const AlsoAbsent: optional<S> = Absent;
record Defaults<T> { enabled: bool = false; value: uint64 = Forward; open: T = Forward; }
const Items: list<optional<S>> = [S.Ready, null];
""",
        [("domain",)],
    )
    result = analyze_sources({("app",): app, ("domain",): domain}, [("app",)])

    def value(name):
        return result.scalar_values[result.symbols[("app", name)].body.value.span]

    assert value("Forward") == ScalarValue(("uint64",), False, (1 << 64) - 1)
    assert value("Later") == value("Forward")
    assert value("Float") == ScalarValue(("float32",), False, 0x3F800001)
    assert value("NegativeZero") == ScalarValue(("float64",), False, 1 << 63)
    assert value("Text") == ScalarValue(("string",), False, "é\0".encode())
    assert value("EnumValue") == ScalarValue(("domain", "State"), False, -1)
    assert value("FlagsValue") == ScalarValue(("domain", "Bits"), False, 1 << 31)
    assert value("Present") == ScalarValue(("uint64",), True, (1 << 64) - 1)
    assert value("Absent") == value("AlsoAbsent") == ScalarValue(("domain", "State"), True, None)
    enabled, field, generic = result.symbols[("app", "Defaults")].body.fields
    assert result.scalar_values[enabled.default.span] == ScalarValue(("bool",), False, False)
    assert result.scalar_values[field.default.span] == value("Forward")
    assert generic.default.span not in result.scalar_values
    items = result.symbols[("app", "Items")].body.value.children
    assert [result.scalar_values[item.span].payload for item in items] == [-1, None]
    with pytest.raises(FrozenInstanceError):
        value("Forward").payload = 0
    with pytest.raises(TypeError):
        result.scalar_values[items[0].span] = value("Forward")


@pytest.mark.parametrize(
    "source",
    [
        "const N: int32 = 1; const S: set<int32> = [N, 1];",
        "const A: bool = false; const B: bool = A; const S: set<bool> = [A, B];",
        r'const K: string = "\u00e9"; const M: map<string, int32> = {"é": 0, K: 1};',
        'enum E { A = 1 } const K: E = E.A; const M: map<E, string> = {E.A: "x", K: "y"};',
        "enum E { A = 1 } const S: list<set<E>> = [[E.A, E.A]];",
    ],
)
def test_duplicate_keys_after_reference_evaluation(tmp_path, source):
    app = make_module(tmp_path, "app", source)
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app}, [("app",)])
    error = raised.value
    assert error.code == "DUPLICATE_COLLECTION_KEY"
    assert len(error.related) == 1
    assert error.related[0].start_offset < error.span.start_offset


@pytest.mark.parametrize("source", ["enum E { A = 1 } const X: E = 1;", "flags F { A = 1 } const X: F = 1;", "enum E { A = 1 } const X: list<E> = [null];"])
def test_nominal_scalar_values_require_member_reference(tmp_path, source):
    app = make_module(tmp_path, "app", source)
    with pytest.raises(SemanticError) as raised:
        analyze_sources({("app",): app}, [("app",)])
    assert raised.value.code == "INVALID_LITERAL_TYPE"


def test_compound_values_and_unimplemented_scalar_types_remain_unmaterialized(tmp_path):
    app = make_module(
        tmp_path,
        "app",
        """record Box<T> { value: T; }
specialize Box<int32> as Alias;
const Unknown: Alias = {};
const Deferred: Box<int32> = Unknown;
const Keys: set<uuid> = ["7d6e889e-8052-42dc-bbd3-647befe57e3e"];
const Absent: optional<Alias> = null;
const Nested: optional<list<int32>> = [1];
""",
    )
    result = analyze_sources({("app",): app}, [("app",)])
    for name in ("Unknown", "Deferred", "Keys", "Absent", "Nested"):
        assert result.symbols[("app", name)].body.value.span not in result.scalar_values
    assert len(result.scalar_values) == 1
