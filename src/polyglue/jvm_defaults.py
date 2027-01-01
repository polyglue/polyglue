from collections.abc import Callable, Mapping
from datetime import date, timedelta
from fractions import Fraction

from polyglue.jvm_file import JvmFile
from polyglue.native_defaults import BACKSLASH, QUOTED, float_from_bits
from polyglue.native_type import NativeType

SMALLEST_LONG = -(1 << 63)

type EnumMembers = Mapping[tuple[str, int], str]


# The values of defaults and constants that Kotlin and Java write in the same way.
class JvmDefaults:
    # The names of the enum members by C name and value, and how the language names an enum.
    def __init__(self, file: JvmFile, members: EnumMembers, spelling: Callable[[NativeType], str]) -> None:
        self.file = file
        self.members = members
        self.spelling = spelling

    def shared(self, native_type: NativeType, payload: object) -> str | None:
        if native_type.temporal:
            assert isinstance(payload, int)
            return self.temporal(native_type.temporal, payload)

        if isinstance(payload, bytes) and native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return self.text(payload)

        assert isinstance(payload, int | bytes)

        if native_type.float_width:
            assert isinstance(payload, int)
            return self.floating(payload, native_type.float_width)

        if native_type.nominal:
            assert isinstance(payload, int)
            return f"{self.spelling(native_type)}.{self.members[native_type.c_name, payload]}"

        return str(payload).lower() if native_type.boolean else None

    # The text between quotes. Java reads a \u escape before it reads the literal, so a quote, a backslash or a line end needs its own escape.
    def text(self, payload: bytes) -> str:
        escapes = QUOTED if self.file.language == "java" else QUOTED | {"$": BACKSLASH + "$"}
        text = []

        for character in payload.decode("utf-8"):
            utf16 = character.encode("utf-16-be")
            units = "".join(f"{BACKSLASH}u{utf16[index : index + 2].hex()}" for index in range(0, len(utf16), 2))
            text.append(escapes.get(character) or (character if " " <= character <= "~" else units))

        return f'"{"".join(text)}"'

    @staticmethod
    def floating(bits: int, width: int) -> str:
        return f"{float32_digits(bits)}f" if width == 32 else repr(float_from_bits(bits, width))

    def temporal(self, kind: str, payload: int) -> str:
        if kind == "date":
            day = date(1970, 1, 1) + timedelta(days=payload)
            return f"{self.file.name('java.time.LocalDate')}.of({day.year}, {day.month}, {day.day})"

        if kind == "time":
            return f"{self.file.name('java.time.LocalTime')}.ofNanoOfDay({payload * 1000}L)"

        if kind == "duration":
            return f"{self.file.name('java.time.Duration')}.ofNanos({self.long(payload)})"

        seconds, micros = divmod(payload, 1_000_000)
        return f"{self.file.name('java.time.Instant')}.ofEpochSecond({seconds}L, {micros * 1000}L)"

    # The negated literal of the smallest number does not fit its own type, so the number is named.
    @staticmethod
    def long(value: int) -> str:
        return "Long.MIN_VALUE" if value == SMALLEST_LONG else f"{value}L"


# The shortest decimal that rounds straight to a float32. The distance to the value below it is never the larger one, so half of it is a safe limit on both sides.
def float32_digits(bits: int) -> str:
    value = float_from_bits(bits, 32)
    magnitude = bits & 0x7FFFFFFF

    if magnitude == 0:
        return repr(value)

    limit = (Fraction(float_from_bits(magnitude, 32)) - Fraction(float_from_bits(magnitude - 1, 32))) / 2
    return next(text for text in (f"{value:.{precision}g}" for precision in range(1, 18)) if abs(Fraction(text) - Fraction(value)) < limit)
