import json
from collections.abc import Callable, Mapping
from dataclasses import replace
from datetime import date
from struct import unpack

from polyglue.collection_value import CollectionValue
from polyglue.native_field import NativeField
from polyglue.temporal_literal import EPOCH

WASM_ARRAY_TYPES = {"bool": "Uint8Array", "float32": "Float32Array", "float64": "Float64Array", "int64": "BigInt64Array", "uint64": "BigUint64Array"} | {f"{name}{width}": f"{prefix}{width}Array" for name, prefix in (("int", "Int"), ("uint", "Uint")) for width in (8, 16, 32)}
DART_ARRAY_TYPES = {"bool": "List<bool>", "int64": "List<BigInt>", "uint64": "List<BigInt>", "float32": "Float32List", "float64": "Float64List"} | {f"{prefix}{width}": f"{prefix.capitalize()}{width}List" for prefix in ("int", "uint") for width in (8, 16, 32)}

BACKSLASH = "\\"
# The characters a quoted literal of Swift, Kotlin or Java escapes by name.
QUOTED = {'"': BACKSLASH + '"', BACKSLASH: BACKSLASH * 2, "\n": BACKSLASH + "n", "\r": BACKSLASH + "r"}


# The JavaScript literal of a date or time type, which equals the value the support decodes: a Date has whole milliseconds, and the decimal text of a duration gives the nearest number.
def wasm_temporal(kind: str, payload: int, js_global: Callable[[str], str]) -> str:
    if kind == "duration":
        return repr(float(f"{payload}e-6")).removesuffix(".0")

    if kind == "date":
        return f'"{date.fromordinal(payload + EPOCH).isoformat()}"'

    if kind == "time":
        return f'"{time_text(payload)}"'

    days, milliseconds = divmod(payload // 1000, 86_400_000)
    seconds, fraction = divmod(milliseconds, 1000)
    suffix = f".{fraction:03}" if fraction else ""
    return f'new {js_global("Date")}("{date.fromordinal(days + EPOCH).isoformat()}T{time_text(seconds * 1_000_000)}{suffix}Z")'


# The canonical text of a time of day: seconds always, and six decimals only when it has a fraction.
def time_text(microseconds: int) -> str:
    seconds, fraction = divmod(microseconds, 1_000_000)
    suffix = f".{fraction:06}" if fraction else ""
    return f"{seconds // 3600:02}:{seconds // 60 % 60:02}:{seconds % 60:02}{suffix}"


# The JavaScript literal of a default. A global takes the name the script knows it by, and an enum value the name of its member.
def wasm_default(field: NativeField, members: Mapping[tuple[str, int], str], js_global: Callable[[str], str]) -> str:
    if field.default is None or field.default.payload is None:
        return "null"

    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if isinstance(field.default, CollectionValue):
        if native_type.identity[0] == "list":
            element = native_type.array_element or native_type.list_element
            assert element is not None
            items = ", ".join(wasm_default(replace(field, type=element, default=value), members, js_global) for value in payload)
            return f"[{items}]"

        element = native_type.array_element
        assert element is not None
        entries = (str(int(value.payload)) if element.boolean else wasm_default(replace(field, type=element, default=value), members, js_global) for value in payload)
        return f"new {js_global(WASM_ARRAY_TYPES[element.identity[0]])}([{', '.join(entries)}])"

    if native_type.temporal:
        assert isinstance(payload, int)
        return wasm_temporal(native_type.temporal, payload, js_global)

    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        return f"{js_global('Uint8Array')}.of({', '.join(str(byte) for byte in payload)})"

    if isinstance(payload, bytes):
        return json.dumps(payload.decode("utf-8"))

    if native_type.float_width:
        return repr(float_from_bits(payload, native_type.float_width))

    if native_type.nominal:
        member = members.get((native_type.c_name, payload))
        return str(payload) if member is None else f"{native_type.cpp_name}.{member}"

    if native_type.c_name in {"int64_t", "uint64_t"}:
        return f"{payload}n"

    return str(payload).lower()


# The Dart literal of a date or time type. It counts no unit past the 53 exact bits of a web integer, and a duration drops what it has below a microsecond, as the support does.
def dart_temporal(kind: str, payload: int) -> str:
    if kind == "date":
        day = date.fromordinal(payload + EPOCH)
        return f"DateTime.utc({day.year}, {day.month}, {day.day})"

    seconds, microseconds = divmod(payload // 1000 if kind == "duration" else payload, 1_000_000)

    if kind == "timestamp":
        days, seconds = divmod(seconds, 86_400)
        day = date.fromordinal(days + EPOCH)
        parts = [day.year, day.month, day.day, seconds // 3600, seconds // 60 % 60, seconds % 60, microseconds // 1000, microseconds % 1000]

        while parts[-1] == 0:
            parts.pop()

        return f"DateTime.utc({', '.join(map(str, parts))})"

    units = [f"{name}: {count}" for name, count in (("seconds", seconds), ("microseconds", microseconds)) if count]
    return f"Duration({', '.join(units)})" if units else "Duration.zero"


def dart_default(field: NativeField, members: dict[tuple[str, int], str], native_int64: bool = False) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if payload is None:
        return "null"

    if isinstance(field.default, CollectionValue):
        element = native_type.array_element or native_type.list_element
        assert element is not None
        items = ", ".join(dart_default(replace(field, type=element, default=value), members, native_int64) for value in payload)

        if native_type.identity[0] == "list":
            return f"[{items}]"

        array_type = "Int64List" if native_int64 and element.c_name == "int64_t" else DART_ARRAY_TYPES[element.identity[0]]
        return f"{array_type}.of([{items}])" if array_type.startswith("List<") else f"{array_type}.fromList([{items}])"

    if native_type.temporal:
        assert isinstance(payload, int)
        return dart_temporal(native_type.temporal, payload)

    if isinstance(payload, bytes) and native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        return f"Uint8List.fromList([{', '.join(str(byte) for byte in payload)}])"

    if isinstance(payload, bytes):
        return json.dumps(payload.decode("utf-8")).replace("$", r"\$")

    if native_type.float_width:
        return repr(float_from_bits(payload, native_type.float_width))

    if native_type.nominal:
        return f"{native_type.cpp_name}.{members[native_type.c_name, payload]}"

    # Dart rejects the literal 9223372036854775808, so the smallest int64 is written as an expression that stays constant.
    if native_int64 and native_type.c_name == "int64_t":
        return "-9223372036854775807 - 1" if payload == -(2**63) else str(payload)

    if native_type.c_name in {"int64_t", "uint64_t"}:
        # A web number holds 53 exact bits.
        return f"BigInt.from({payload})" if isinstance(payload, int) and abs(payload) < 2**53 else f"BigInt.parse('{payload}')"

    return str(payload).lower()


def float_from_bits(bits: int, width: int) -> float:
    return unpack(">f" if width == 32 else ">d", bits.to_bytes(width // 8, "big"))[0]
