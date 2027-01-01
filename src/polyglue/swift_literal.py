from dataclasses import replace
from datetime import date

from polyglue.collection_value import CollectionValue
from polyglue.native_constants import float_text
from polyglue.native_defaults import QUOTED
from polyglue.native_field import NativeField
from polyglue.swift_names import swift_identifier
from polyglue.swift_spelling import SwiftSpelling
from polyglue.temporal_literal import EPOCH


# Writes the defaults and constants of the IDL as Swift literals.
class SwiftLiteral:
    def __init__(self, spelling: SwiftSpelling, members: dict[tuple[str, int], str]) -> None:
        self.spelling = spelling
        self.members = members

    def value(self, field: NativeField) -> str:
        assert field.default is not None
        payload = field.default.payload
        native_type = field.type.optional_payload or field.type

        if payload is None:
            return "nil"

        if isinstance(field.default, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None
            return f"[{', '.join(self.value(replace(field, type=element, default=value)) for value in payload)}]"

        if native_type.temporal:
            assert isinstance(payload, int)
            return self.temporal(native_type.temporal, payload)

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            assert isinstance(payload, bytes)
            return f"{self.spelling.foundation('Data')}([{', '.join(f'0x{byte:02x}' for byte in payload)}])"

        if isinstance(payload, bytes):
            escaped = "".join(QUOTED.get(character) or (character if character.isprintable() else f"\\u{{{ord(character):x}}}") for character in payload.decode("utf-8"))
            return f'"{escaped}"'

        assert isinstance(payload, int)

        if native_type.float_width:
            return float_text(native_type.float_width, payload)

        if native_type.nominal:
            return f"{self.spelling.type(native_type)}.{swift_identifier(self.members[native_type.c_name, payload])}"

        return str(payload).lower()

    # The literals follow the arithmetic of the support, so a default equals the value that crossed.
    def temporal(self, kind: str, payload: int) -> str:
        if kind == "date":
            day = date.fromordinal(payload + EPOCH)
            return f"{self.spelling.foundation('DateComponents')}(year: {day.year}, month: {day.month}, day: {day.day})"

        if kind == "time":
            seconds, microseconds = divmod(payload, 1_000_000)
            return f"{self.spelling.foundation('DateComponents')}(hour: {seconds // 3600}, minute: {seconds // 60 % 60}, second: {seconds % 60}, nanosecond: {microseconds * 1000})"

        if kind == "timestamp":
            return f"{self.spelling.foundation('Date')}(timeIntervalSinceReferenceDate: {(float(payload) - 978_307_200_000_000) / 1_000_000!r})"

        return repr(float(payload) / 1_000_000_000)
