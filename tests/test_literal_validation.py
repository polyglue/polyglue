import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule


def analyze(tmp_path, source: str):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    (tmp_path / "idl").mkdir(exist_ok=True)
    path = tmp_path / "idl" / "app.idl"
    path.write_text(source, encoding="utf-8")
    return analyze_sources({("app",): SourceModule(manifest)}, [("app",)])


@pytest.mark.parametrize(("name", "minimum", "maximum"), [(f"int{bits}", -(1 << (bits - 1)), (1 << (bits - 1)) - 1) for bits in (8, 16, 32, 64)] + [(f"uint{bits}", 0, (1 << bits) - 1) for bits in (8, 16, 32, 64)])
def test_integer_boundaries(tmp_path, name, minimum, maximum):
    analyze(tmp_path, f"const Low: {name} = {minimum}; const High: {name} = {maximum};")
    for value in (minimum - 1, maximum + 1):
        with pytest.raises(SemanticError) as raised:
            analyze(tmp_path, f"const Bad: {name} = {value};")
        assert raised.value.code == "INTEGER_RANGE"


def test_direct_literals_defaults_and_deferred_references(tmp_path):
    result = analyze(
        tmp_path,
        r"""enum State { Ready = 1 }
const Count: int32 = 5;
const StateValue: State = State.Ready;
const Text: string = "a\u0000\uD83D\uDE00";
const Real: float64 = 1.5;
const Values: list<optional<int8>> = [null, -128, 127];
const Flags: array<bool> = [true, false];
const Keys: set<string> = [];
const Lookup: map<string, optional<list<uint64>>> = {"a": [0, 18446744073709551615], "b": null};
record Item<T> { item: T = 1; count: int32 = Count; enabled: bool = true; maybe: optional<string> = null; value: int8 = -128; omitted: string; }
""",
    )
    assert len(result.symbols) == 10


@pytest.mark.parametrize(
    ("source", "code", "token"),
    [
        ("const C: bool = 1;", "INVALID_LITERAL_TYPE", "1"),
        ("const C: string = false;", "INVALID_LITERAL_TYPE", "false"),
        ("const C: int32 = true;", "INVALID_LITERAL_TYPE", "true"),
        ("const C: int32 = 1.5;", "INVALID_LITERAL_TYPE", "1.5"),
        ("const C: string = null;", "INVALID_LITERAL_TYPE", "null"),
        ("const C: optional<bool> = 1;", "INVALID_LITERAL_TYPE", "1"),
        ("const C: list<int32> = {};", "INVALID_LITERAL_TYPE", "{}"),
        ("const C: map<string, bool> = [];", "INVALID_LITERAL_TYPE", "[]"),
        ("const C: list<optional<uint8>> = [null, 256];", "INTEGER_RANGE", "256"),
        ('const C: map<int32, bool> = {"x": true};', "INVALID_LITERAL_TYPE", '"x"'),
        ('const C: map<string, bool> = {"x": 1};', "INVALID_LITERAL_TYPE", "1"),
        ("record R { x: uint16 = -1; }", "INTEGER_RANGE", "-1"),
        ("const C: array<bool> = [1];", "INVALID_LITERAL_TYPE", "1"),
        ("const C: set<string> = [false];", "INVALID_LITERAL_TYPE", "false"),
        ('const C: date = "2026-13-01";', "INVALID_TEMPORAL_LITERAL", '"2026-13-01"'),
        ("private const C: Result<int32, string> = [1, true];", "INVALID_LITERAL_TYPE", "[1, true]"),
        ("record User { id: int32; } private const C: User = 5;", "INVALID_LITERAL_TYPE", "5"),
        ("record User { id: int32; } record Page { users: list<User> = [null]; }", "INVALID_LITERAL_TYPE", "null"),
        ('record Visit { id: optional<uuid> = "a"; }', "INVALID_LITERAL_TYPE", '"a"'),
    ],
)
def test_direct_literal_errors_report_exact_source(tmp_path, source, code, token):
    with pytest.raises(SemanticError) as raised:
        analyze(tmp_path, source)
    error = raised.value
    assert error.code == code
    assert source[error.span.start_offset : error.span.end_offset] == token


def test_nested_collection_validation_is_iterative(tmp_path):
    depth = 250
    source = "const Nested: " + "list<" * depth + "int8" + ">" * depth + " = " + "[" * depth + "128" + "]" * depth + ";"
    with pytest.raises(SemanticError) as raised:
        analyze(tmp_path, source)
    assert raised.value.code == "INTEGER_RANGE"


def test_float_literals_and_direct_key_equality(tmp_path):
    analyze(
        tmp_path,
        r"""const Value: float32 = 1.00000005960464477539062500000001;
const Values: array<float64> = [1, -0.0, 5e-324];
const TextKeys: set<string> = ["é", "e\u0301", "😀"];
const BoolKeys: map<bool, int32> = {true: 1, false: 2};
const Integers: set<int64> = [+01, -1, 0];
const Count: int32 = 1;
const Pending: set<int32> = [Count, 2];
enum State { Ready = 1 }
const Nominal: set<State> = [State.Ready];
""",
    )


@pytest.mark.parametrize(
    ("source", "code", "token"),
    [
        ("const C: float32 = 3.5e38;", "FLOAT_RANGE", "3.5e38"),
        ("record R { x: float64 = 1e309; }", "FLOAT_RANGE", "1e309"),
        ("const C: float64 = true;", "INVALID_LITERAL_TYPE", "true"),
        ("const C: set<int32> = [+01, 1];", "DUPLICATE_COLLECTION_KEY", "1"),
        ("const C: map<int32, bool> = {-0: true, 0: false};", "DUPLICATE_COLLECTION_KEY", "0"),
        ("const C: set<bool> = [true, false, true];", "DUPLICATE_COLLECTION_KEY", "true"),
        (r'const C: map<string, int32> = {"é": 1, "\u00e9": 2};', "DUPLICATE_COLLECTION_KEY", r'"\u00e9"'),
        (r'const C: set<string> = ["😀", "\uD83D\uDE00"];', "DUPLICATE_COLLECTION_KEY", r'"\uD83D\uDE00"'),
        ("const C: list<set<uint8>> = [[2, 2]];", "DUPLICATE_COLLECTION_KEY", "2"),
    ],
)
def test_float_and_duplicate_key_diagnostics(tmp_path, source, code, token):
    with pytest.raises(SemanticError) as raised:
        analyze(tmp_path, source)
    error = raised.value
    assert error.code == code
    assert source[error.span.start_offset : error.span.end_offset] == token
    if code == "DUPLICATE_COLLECTION_KEY":
        assert len(error.related) == 1
        assert error.related[0].start_offset < error.span.start_offset
