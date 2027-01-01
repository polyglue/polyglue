from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.native_constants import CHARACTERS, c_float, integer
from polyglue.native_type import NativeType
from polyglue.objc_types import ObjcTypes

# The expression that the support turns into the Foundation type of each date and time type.
TEMPORAL_VALUES = {"date": "std::chrono::sys_days(std::chrono::days({}))", "time": "std::chrono::microseconds({})", "timestamp": "polyglue::objc::Times::Timestamp(std::chrono::microseconds({}))", "duration": "std::chrono::nanoseconds({})"}


# Writes the defaults and constants of the IDL as Objective-C literals.
class ObjcLiteral:
    def __init__(self, types: ObjcTypes, members: dict[tuple[str, int], str]) -> None:
        self.types = types
        self.members = members

    def value(self, native_type: NativeType, value: SourceValue) -> str:
        return self.item(native_type.optional_payload, value) if native_type.optional_payload is not None else self.plain(native_type, value)

    # A value where only an object fits, such as an item of a list.
    def item(self, native_type: NativeType, value: SourceValue) -> str:
        literal = self.plain(native_type, value)
        return literal if value.payload is None or self.types.is_object(native_type) else f"@({literal})"

    def plain(self, native_type: NativeType, value: SourceValue) -> str:
        payload = value.payload

        if payload is None:
            return "nil"

        if isinstance(value, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None
            return f"@[{', '.join(self.item(element, entry) for entry in payload)}]"

        if native_type.temporal:
            return f"polyglue::objc::Times::{native_type.temporal}({TEMPORAL_VALUES[native_type.temporal].format(integer('int64_t', int(payload)))})"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            assert isinstance(payload, bytes)
            return f'[NSData dataWithBytes:"{"".join(f"\\x{byte:02x}" for byte in payload)}" length:{len(payload)}]'

        if isinstance(payload, bytes):
            return f'@"{"".join(ObjcLiteral.character(character) for character in payload.decode("utf-8"))}"'

        assert isinstance(payload, int)

        if native_type.nominal == "enum":
            return f"{self.types.name(native_type)}{self.members[native_type.c_name, payload]}"

        if native_type.boolean:
            return "YES" if payload else "NO"

        return c_float(native_type.float_width, payload) if native_type.float_width else integer("uint32_t" if native_type.nominal else native_type.c_name, payload)

    @staticmethod
    def character(character: str) -> str:
        return CHARACTERS.get(ord(character)) or (character if character.isprintable() else "".join(f"\\{byte:03o}" for byte in character.encode("utf-8")))
