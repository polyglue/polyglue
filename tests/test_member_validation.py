import pytest

from polyglue.semantic_error import SemanticError
from polyglue.source_frontend import analyze_sources
from polyglue.source_module import SourceModule


def analyze(tmp_path, source: str):
    manifest = tmp_path / "module.yaml"
    manifest.write_text("module: {name: app}", encoding="utf-8")
    (tmp_path / "idl").mkdir(exist_ok=True)
    path = tmp_path / "idl" / "app.idl"
    path.write_text("module app;\n" + source, encoding="utf-8")
    return analyze_sources({("app",): SourceModule(manifest)}, [("app",)])


def test_valid_members_and_flag_masks(tmp_path):
    result = analyze(
        tmp_path,
        """enum Signed { Min = -2147483648, Max = +2147483647, Zero = -0 }
flags Permissions { Combined = 2147483649, Read = 1, High = 2147483648, Empty = 0 }
flags EmptyMask { Empty = 0 }
flags Full { All = 4294967295, """
        + ", ".join(f"Bit{index} = {1 << index}" for index in range(32))
        + """ }
record Value<T> { item: T; Item: int32; }
variant Outcome { Empty; Full: int32; }
interface Service { find(id: int32): void; find(id: string): void; }
callback Changed(id: int32): void;
const Count: int32 = 1;
""",
    )
    assert len(result.symbols) == 9


@pytest.mark.parametrize(
    ("source", "code"),
    [
        ("record R { x: int32; x: string; }", "DUPLICATE_MEMBER"),
        ("record R<T> { T: int32; }", "DUPLICATE_MEMBER"),
        ("enum E { X = 1, X = 2 }", "DUPLICATE_MEMBER"),
        ("flags F { X = 1, X = 2 }", "DUPLICATE_MEMBER"),
        ("variant V { X; X: int32; }", "DUPLICATE_MEMBER"),
        ("callback C(x: int32, x: string): void;", "DUPLICATE_MEMBER"),
        ("interface I { m(x: int32, x: int32): void; }", "DUPLICATE_MEMBER"),
        ("enum E { X = +01, Y = 1 }", "DUPLICATE_ENUM_VALUE"),
        ("flags F { X = 0, Y = -0 }", "DUPLICATE_ENUM_VALUE"),
    ],
)
def test_duplicates_have_both_source_locations(tmp_path, source, code):
    with pytest.raises(SemanticError) as raised:
        analyze(tmp_path, source)
    error = raised.value
    assert error.code == code
    assert len(error.related) == 1
    assert error.span.source_name == error.related[0].source_name
    assert error.span.start_offset > error.related[0].start_offset


@pytest.mark.parametrize("source", ["enum E { X = -2147483649 }", "enum E { X = 2147483648 }", "flags F { X = -1 }", "flags F { X = 4294967296 }", "enum E { X = " + "9" * 5000 + " }"])
def test_integer_bounds_and_oversized_tokens(tmp_path, source):
    with pytest.raises(SemanticError) as raised:
        analyze(tmp_path, source)
    assert raised.value.code == "INTEGER_RANGE"
    assert raised.value.span.line == 2


def test_long_leading_zeroes_are_mathematically_valid(tmp_path):
    result = analyze(tmp_path, "enum E { X = +" + "0" * 5000 + "1 }")
    assert ("app", "E") in result.symbols


@pytest.mark.parametrize("source", ["flags F { Both = 3 }", "flags F { Read = 1, Unknown = 5 }", "flags F { High = 2147483648, Unknown = 2147483650 }"])
def test_flags_cannot_invent_bits(tmp_path, source):
    with pytest.raises(SemanticError) as raised:
        analyze(tmp_path, source)
    assert raised.value.code == "UNKNOWN_FLAG_BITS"
    assert raised.value.span.line == 2
