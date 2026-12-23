import math
import struct
from collections.abc import Sequence


# The case values of Python, written apart from those of every other host.
class PythonCases:
    BOOLEANS = (("scalars.bool.false", False), ("scalars.bool.true", True))
    # The accents of the word are separate code points, so a host that normalizes text fails.
    TEXTS = (("strings.string.empty", ""), ("strings.string.unicode", "Ac\u0327a\u0303o \u6771\u4eac \U0001f389"), ("strings.string.embedded-nul", "a\0b"))
    BYTES = (("strings.bytes.empty", b""), ("strings.bytes.embedded-nul", b"\x00\x01\x00\xff"), ("strings.bytes.large", bytes(index * 31 % 251 for index in range(1 << 20))))
    # A surrogate without its pair has no UTF-8 form.
    MALFORMED_TEXT = "a\ud800b"

    @staticmethod
    def integers(name: str, width: int, *, signed: bool) -> Sequence[tuple[str, int]]:
        minimum = -(1 << (width - 1)) if signed else 0
        maximum = (1 << (width - 1 if signed else width)) - 1
        return ((f"scalars.{name}.minimum", minimum), (f"scalars.{name}.maximum", maximum), (f"scalars.{name}.zero", 0))

    @staticmethod
    def floats(name: str, subnormal: float, maximum: float) -> Sequence[tuple[str, float]]:
        return ((f"scalars.{name}.negative-zero", -0.0), (f"scalars.{name}.nan", math.nan), (f"scalars.{name}.infinity", math.inf), (f"scalars.{name}.subnormal", subnormal), (f"scalars.{name}.maximum", maximum))

    # The value after a known one. The first match counts, because the minimum of an unsigned type is zero.
    @staticmethod
    def follow[T](table: Sequence[tuple[str, T]], value: T) -> T:
        for index, (_, known) in enumerate(table):
            if PythonCases.same(known, value):
                return table[(index + 1) % len(table)][1]

        raise ValueError("Python received a value that is not a case")

    # Values are equal when they have one type and one value. Floats compare by their bits, and every NaN is equal.
    @staticmethod
    def same(left: object, right: object) -> bool:
        if type(left) is not type(right):
            return False

        if isinstance(left, float) and isinstance(right, float):
            return (math.isnan(left) and math.isnan(right)) or struct.pack("<d", left) == struct.pack("<d", right)

        return left == right


INT8 = PythonCases.integers("int8", 8, signed=True)
INT16 = PythonCases.integers("int16", 16, signed=True)
INT32 = PythonCases.integers("int32", 32, signed=True)
INT64 = PythonCases.integers("int64", 64, signed=True)
UINT8 = PythonCases.integers("uint8", 8, signed=False)
UINT16 = PythonCases.integers("uint16", 16, signed=False)
UINT32 = PythonCases.integers("uint32", 32, signed=False)
UINT64 = PythonCases.integers("uint64", 64, signed=False)
FLOAT32 = PythonCases.floats("float32", 2.0**-149, (2 - 2.0**-23) * 2.0**127)
FLOAT64 = PythonCases.floats("float64", 5e-324, 1.7976931348623157e308)
