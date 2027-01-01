from collections.abc import Iterable, Iterator

from polyglue.native_type import NativeType

# The C type and the header of each built-in type of the IDL that is not a number.
BUILTINS = {
    "void": ("void", ""),
    "bool": ("uint8_t", ""),
    "float32": ("float", ""),
    "float64": ("double", ""),
    "string": ("polyglue_bytes_view", ""),
    "bytes": ("polyglue_bytes_view", ""),
    "date": ("polyglue_date", "polyglue/time.h"),
    "time": ("polyglue_time", "polyglue/time.h"),
    "timestamp": ("polyglue_timestamp", "polyglue/time.h"),
    "duration": ("polyglue_duration", "polyglue/time.h"),
    "uuid": ("polyglue_uuid", "polyglue/uuid.h"),
    "DataView": ("polyglue_bytes_view", ""),
    "MutableDataView": ("polyglue_mutable_bytes_view", "polyglue/data.h"),
    "DataRef": ("polyglue_data_ref", "polyglue/data.h"),
}


# Writes the C types of the IDL. A list, a set, a map and a result have one fixed type each, so a comment says what they hold.
class CSpelling:
    @staticmethod
    def type(native_type: NativeType) -> str:
        if native_type.interface:
            return f"{native_type.interface}_ref"

        if native_type.weak_target is not None or native_type.stream_element is not None:
            return "polyglue_token"

        if native_type.optional_payload is not None:
            return f"const {CSpelling.type(native_type.optional_payload)} *"

        if native_type.result_arguments:
            return "polyglue_result"

        if native_type.map_value is not None:
            return "polyglue_map"

        if CSpelling.packed_bytes(native_type):
            return "polyglue_bytes_view"

        if CSpelling.element(native_type) is not None:
            return "polyglue_list"

        if len(native_type.identity) > 1:
            return native_type.c_name

        return BUILTINS[native_type.identity[0]][0] if native_type.identity[0] in BUILTINS else native_type.c_name

    # A declaration of a parameter or a member, where a pointer stays with its name.
    @staticmethod
    def declare(native_type: NativeType, name: str) -> str:
        spelled = CSpelling.type(native_type)
        return f"{spelled}{'' if spelled.endswith('*') else ' '}{name}"

    # A list of bytes is a block of bytes, like the bytes type.
    @staticmethod
    def packed_bytes(native_type: NativeType) -> bool:
        return native_type.array_element is not None and native_type.array_element.identity == ("uint8",)

    @staticmethod
    def element(native_type: NativeType) -> NativeType | None:
        return native_type.set_key or native_type.record_element or native_type.list_element or native_type.array_element

    # What a value holds, in the words of its comment, or nothing when its C type says it.
    @staticmethod
    def comment(native_type: NativeType) -> str:
        inner = native_type.optional_payload or native_type
        return "" if CSpelling.words(inner) == CSpelling.type(inner) else CSpelling.words(inner)

    @staticmethod
    def words(native_type: NativeType) -> str:
        if native_type.weak_target is not None:
            return f"weak {CSpelling.type(native_type.weak_target)}"

        if native_type.stream_element is not None:
            return f"stream of {CSpelling.words(native_type.stream_element)}"

        if native_type.optional_payload is not None:
            return f"optional {CSpelling.words(native_type.optional_payload)}"

        if native_type.result_arguments:
            success, error = native_type.result_arguments
            return f"result of {CSpelling.words(success)}, or the error {CSpelling.words(error)}"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"map of {CSpelling.words(native_type.set_key)} to {CSpelling.words(native_type.map_value)}"

        element = CSpelling.element(native_type)

        if element is not None and not CSpelling.packed_bytes(native_type):
            return f"{'set' if native_type.set_key else 'list'} of {CSpelling.words(element)}"

        return CSpelling.type(native_type)

    # The interfaces a type names, whose references a header declares before it uses them.
    @staticmethod
    def references(native_types: Iterable[NativeType]) -> tuple[str, ...]:
        found = set()

        for native_type in native_types:
            inner = (native_type.weak_target, native_type.optional_payload, native_type.set_key, native_type.map_value, native_type.stream_element, CSpelling.element(native_type), *native_type.result_arguments)
            found.update(CSpelling.references(item for item in inner if item is not None))

            if native_type.interface:
                found.add(native_type.interface)

        return tuple(sorted(found))

    # The structs and enums a type names, with whether it holds each one in place.
    @staticmethod
    def structs(native_type: NativeType, complete: bool = True) -> Iterator[tuple[NativeType, bool]]:
        if native_type.record or native_type.nominal:
            yield native_type, complete
            return

        for inner in (native_type.optional_payload, native_type.set_key, native_type.map_value, native_type.stream_element, *native_type.result_arguments):
            if inner is not None:
                yield from CSpelling.structs(inner, complete)

        element = native_type.record_element or native_type.list_element or native_type.array_element

        if element is not None:
            yield from CSpelling.structs(element, False)

    # A token, which a call gives to its caller.
    @staticmethod
    def ticket(native_type: NativeType) -> bool:
        return bool(native_type.interface or native_type.weak_target or native_type.stream_element or native_type.data_ref)

    # A value that borrows nothing: a number, an enum, a date or a record of them, whose names the set has.
    @staticmethod
    def plain(native_type: NativeType, records: frozenset[str]) -> bool:
        if CSpelling.ticket(native_type) or native_type.optional_payload or native_type.result_arguments or CSpelling.element(native_type):
            return False

        return native_type.c_name in records or bool(native_type.nominal) or (len(native_type.identity) == 1 and native_type.identity[0] not in {"string", "bytes"})

    @staticmethod
    def header(native_type: NativeType) -> str:
        if native_type.stream_element is not None:
            return "polyglue/stream.h"

        return BUILTINS.get(native_type.identity[0], ("", ""))[1] if len(native_type.identity) == 1 else ""
