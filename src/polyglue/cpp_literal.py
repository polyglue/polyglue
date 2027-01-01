from collections.abc import Mapping
from datetime import date

from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.cpp_spelling import CppSpelling
from polyglue.native_constants import c_float, c_string
from polyglue.native_type import NativeType
from polyglue.temporal_literal import EPOCH


# Writes a default or a constant of the IDL as a C++ expression.
class CppLiteral:
    def __init__(self, spelling: CppSpelling, members: Mapping[tuple[tuple[str, ...], int], str]) -> None:
        self.spelling = spelling
        self.members = members

    # The value of a declaration that already names the type, so a list writes only its items.
    def write(self, native_type: NativeType, value: SourceValue) -> str:
        payload = value.payload

        if payload is None:
            return "std::nullopt"

        single = native_type.optional_payload or native_type

        if isinstance(value, CollectionValue):
            element = single.array_element or single.list_element
            assert element is not None
            items = "{" + ", ".join(self.write(element, item) for item in payload if not isinstance(item, tuple)) + "}"
            return f"{self.spelling.local(single)}{items}" if native_type.optional_payload else items

        if isinstance(payload, bytes):
            text = self.block(single, payload)
            return f"{self.spelling.local(single)}{text}" if native_type.optional_payload and text.startswith("{") else text

        assert isinstance(payload, int)

        if single.temporal:
            return self.temporal(single, payload)

        if single.nominal:
            return f"{self.spelling.local(single)}::{self.members[single.identity, payload]}"

        if single.float_width:
            return c_float(single.float_width, payload).strip("()")

        if single.boolean:
            return "true" if payload else "false"

        return CppLiteral.integer(single.c_name, payload)

    # A text that holds a zero byte needs its size, because a C++ literal would end there.
    def block(self, native_type: NativeType, payload: bytes) -> str:
        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return "{" + ", ".join(f"0x{byte:02x}" for byte in payload) + "}"

        return f"std::string({c_string(payload)}, {len(payload)})" if b"\0" in payload else c_string(payload)

    def temporal(self, native_type: NativeType, payload: int) -> str:
        if native_type.temporal == "date":
            return calendar_date(payload)

        if native_type.temporal == "time":
            return time_of_day(payload)

        number = CppLiteral.integer("int64_t", payload)

        if native_type.temporal == "duration":
            return f"std::chrono::nanoseconds({number})"

        return f"std::chrono::sys_time<std::chrono::microseconds>(std::chrono::microseconds({number}))"

    @staticmethod
    def integer(c_name: str, payload: int) -> str:
        if c_name == "uint64_t" and payload >= 1 << 63:
            return f"{payload}u"

        # The smallest 64-bit number has no positive counterpart to negate.
        return "INT64_MIN" if payload == -(1 << 63) else str(payload)


# A date as a person writes it.
def calendar_date(days: int) -> str:
    value = date.fromordinal(EPOCH + days)
    return f"std::chrono::year({value.year}) / {value.month} / {value.day}"


# A time of day in the units a person writes it with.
def time_of_day(microseconds: int) -> str:
    units = (("hours", 3_600_000_000), ("minutes", 60_000_000), ("seconds", 1_000_000), ("microseconds", 1))
    parts = []

    for name, size in units:
        count, microseconds = divmod(microseconds, size)

        if count:
            parts.append(f"std::chrono::{name}({count})")

    return " + ".join(parts) or "std::chrono::microseconds(0)"
