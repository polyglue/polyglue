import json
from collections.abc import Callable
from dataclasses import replace
from datetime import date
from struct import unpack

from polyglue.collection_value import CollectionValue
from polyglue.native_field import NativeField
from polyglue.native_type import NativeType
from polyglue.swift_profile import swift_identifier, swift_type
from polyglue.temporal_literal import EPOCH

WASM_ARRAY_TYPES = {"bool": "Uint8Array", "float32": "Float32Array", "float64": "Float64Array", "int64": "BigInt64Array", "uint64": "BigUint64Array"} | {f"{name}{width}": f"{prefix}{width}Array" for name, prefix in (("int", "Int"), ("uint", "Uint")) for width in (8, 16, 32)}
KOTLIN_ARRAY_ELEMENTS = {"bool": "Boolean", "float32": "Float", "float64": "Double"} | {f"{prefix}int{width}": unsigned + name for prefix, unsigned in (("", ""), ("u", "U")) for width, name in ((8, "Byte"), (16, "Short"), (32, "Int"), (64, "Long"))}
JAVA_ARRAY_TYPES = {"bool": "boolean", "int8_t": "byte", "int16_t": "short", "int32_t": "int", "int64_t": "long", "uint8_t": "short", "uint16_t": "int", "uint32_t": "long", "uint64_t": "java.math.BigInteger", "float": "float", "double": "double"}
DART_ARRAY_TYPES = {"bool": "List<bool>", "int64": "List<BigInt>", "uint64": "List<BigInt>", "float32": "Float32List", "float64": "Float64List"} | {f"{prefix}{width}": f"{prefix.capitalize()}{width}List" for prefix in ("int", "uint") for width in (8, 16, 32)}


# The spelling of each default function gives the qualified name of a type, which another module can declare.
def cpp_default(field: NativeField, spelling: Callable[[NativeType], str]) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if payload is None:
        return "::std::nullopt"

    if isinstance(field.default, CollectionValue):
        element = native_type.array_element or native_type.list_element
        assert element is not None
        items = ", ".join(cpp_default(replace(field, type=element, default=value), spelling) for value in payload)
        return f"{spelling(native_type)}{{{items}}}"

    if native_type.temporal:
        assert isinstance(payload, int)
        number = int64_literal(payload)
        return {"date": f"::std::chrono::year_month_day{{::std::chrono::sys_days{{::std::chrono::days{{{payload}}}}}}}", "timestamp": f"::polyglue::Timestamp{{::std::chrono::microseconds{{{number}}}}}", "duration": f"::std::chrono::nanoseconds{{{number}}}"}[native_type.temporal]

    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        return f"{spelling(native_type)}{{{', '.join(f'0x{byte:02x}' for byte in payload)}}}"

    if isinstance(payload, bytes):
        escaped = "".join(f"\\x{byte:02x}" for byte in payload)
        return f'::std::string("{escaped}", {len(payload)})'

    if native_type.nominal == "flags":
        return f"{spelling(native_type)}::fromBits(UINT32_C({payload}))"

    if native_type.nominal == "enum":
        return f"static_cast<{spelling(native_type)}>({payload})"

    return scalar_default(field)


# A number, a boolean or an enum value as a C++ literal of its representation.
def scalar_default(field: NativeField) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type
    assert isinstance(payload, int)

    if native_type.float_width:
        width = native_type.float_width
        number = float_from_bits(payload, width)
        return number.hex() + ("f" if width == 32 else "")

    if native_type.boolean:
        return str(payload).lower()

    if native_type.c_name == "uint64_t":
        return f"UINT64_C({payload})"

    if native_type.c_name == "int64_t":
        return int64_literal(payload)

    return str(payload)


# The C literal of the smallest int64 has no positive counterpart to negate, so the limit is named.
def int64_literal(value: int) -> str:
    return "INT64_MIN" if value == -(1 << 63) else f"INT64_C({value})"


def swift_default(field: NativeField, members: dict[tuple[str, int], str], spelling: Callable[[NativeType], str]) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if payload is None:
        return "nil"

    if isinstance(field.default, CollectionValue):
        element = native_type.array_element or native_type.list_element
        assert element is not None
        values = ", ".join(swift_default(replace(field, type=element, default=value), members, spelling) for value in payload)
        return f"{swift_type(native_type)}([{values}])"

    if native_type.temporal:
        label = {"date": "uncheckedEpochDays", "timestamp": "microseconds", "duration": "nanoseconds"}[native_type.temporal]
        return f"{swift_type(native_type)}({label}: {payload})"

    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        return f"Foundation.Data([{', '.join(f'0x{byte:02x}' for byte in payload)}])"

    if isinstance(payload, bytes):
        escaped = "".join(f"\\u{{{ord(character):x}}}" for character in payload.decode("utf-8"))
        return f'"{escaped}"'

    if native_type.float_width:
        name = "Float" if native_type.float_width == 32 else "Double"
        return f"Swift.{name}(bitPattern: {payload})"

    if native_type.nominal:
        member = swift_identifier(members[native_type.c_name, payload])
        return f"{spelling(native_type)}.{member}"

    return str(payload).lower()


def kotlin_default(field: NativeField, members: dict[tuple[str, int], str], spelling: Callable[[NativeType], str]) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if payload is None:
        return "null"

    if isinstance(field.default, CollectionValue):
        element = native_type.array_element or native_type.list_element
        assert element is not None
        values = ", ".join(kotlin_default(replace(field, type=element, default=value), members, spelling) for value in payload)

        if native_type.identity[0] == "list":
            return f"kotlin.collections.listOf({values})"

        name = KOTLIN_ARRAY_ELEMENTS[element.identity[0]]
        return f"kotlin.{name[0].lower() + name[1:]}ArrayOf({values})"

    if native_type.temporal:
        word = "kotlin.Long.MIN_VALUE" if payload == -(1 << 63) else f"{payload}L"
        return f"polyglue.support.kotlin.decode{native_type.temporal.capitalize()}({word})"

    # A Kotlin byte is signed, so each byte above 127 is written as its two's complement value.
    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        values = ", ".join(str(byte - 256 if byte > 127 else byte) for byte in payload)
        return f"kotlin.byteArrayOf({values})"

    if isinstance(payload, bytes):
        utf16 = payload.decode("utf-8").encode("utf-16-be")
        escaped = "".join(f"\\u{utf16[index : index + 2].hex()}" for index in range(0, len(utf16), 2))
        return f'"{escaped}"'

    if native_type.float_width:
        if native_type.float_width == 32:
            return f"kotlin.Float.fromBits(0x{payload:08x}u.toInt())"

        return f"kotlin.Double.fromBits(0x{payload:016x}uL.toLong())"

    if native_type.nominal:
        return f"{spelling(native_type)}.`{members[native_type.c_name, payload]}`"

    if native_type.boolean:
        return str(payload).lower()

    # The negated literal of a signed minimum does not fit its own type in Kotlin, so the minimum is named.
    minimums = {"int8_t": ("Byte", -(1 << 7)), "int16_t": ("Short", -(1 << 15)), "int32_t": ("Int", -(1 << 31)), "int64_t": ("Long", -(1 << 63))}

    if native_type.c_name in minimums and payload == minimums[native_type.c_name][1]:
        return f"kotlin.{minimums[native_type.c_name][0]}.MIN_VALUE"

    if native_type.c_name == "int64_t":
        return f"{payload}L"

    suffix = {"int8_t": ".toByte()", "int16_t": ".toShort()", "uint8_t": "u.toUByte()", "uint16_t": "u.toUShort()", "uint32_t": "u", "uint64_t": "uL"}.get(native_type.c_name, "")

    if suffix.startswith("."):
        return f"({payload}){suffix}"

    return f"{payload}{suffix}"


# A Java literal for a default or constant. Unsigned values widen to the next signed type, uint64 is an exact BigInteger and floats keep their exact bits.
def java_default(field: NativeField, members: dict[tuple[str, int], str], spelling: Callable[[NativeType], str], boxed: bool = False) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type
    boxed = boxed or field.type.optional_payload is not None

    if payload is None:
        return "null"

    if isinstance(field.default, CollectionValue):
        element = native_type.array_element or native_type.list_element
        assert element is not None
        listed = native_type.identity[0] == "list"
        values = ", ".join(java_default(replace(field, type=element, default=value), members, spelling, listed) for value in payload)

        if listed:
            return f"java.util.List.of({values})"

        return f"new {JAVA_ARRAY_TYPES.get(element.c_name, element.cpp_name)}[] {{{values}}}"

    if native_type.temporal:
        word = "java.lang.Long.MIN_VALUE" if payload == -(1 << 63) else f"{payload}L"
        return f"polyglue.support.TimeValues.decode{native_type.temporal.capitalize()}({word})"

    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        values = ", ".join(f"(byte) {byte}" for byte in payload)
        return f"new byte[] {{{values}}}"

    if isinstance(payload, bytes):
        utf16 = payload.decode("utf-8").encode("utf-16-be")
        escaped = "".join(f"\\u{utf16[index : index + 2].hex()}" for index in range(0, len(utf16), 2))
        return f'"{escaped}"'

    if native_type.float_width == 32:
        return f"java.lang.Float.intBitsToFloat(0x{payload:08x})"

    if native_type.float_width == 64:
        return f"java.lang.Double.longBitsToDouble(0x{payload:016x}L)"

    if native_type.nominal:
        return f"{spelling(native_type)}.{members[native_type.c_name, payload]}"

    if native_type.boolean:
        return str(payload).lower()

    if native_type.c_name == "uint64_t":
        return f'new java.math.BigInteger("{payload}")'

    # The negated literal of a signed minimum does not fit its own type in Java, so the minimum is named.
    minimums = {"int32_t": ("Integer", -(1 << 31)), "int64_t": ("Long", -(1 << 63))}

    if native_type.c_name in minimums and payload == minimums[native_type.c_name][1]:
        return f"java.lang.{minimums[native_type.c_name][0]}.MIN_VALUE"

    if native_type.c_name in {"int64_t", "uint32_t"}:
        return f"{payload}L"

    # A narrow literal needs a cast, and a boxed one also needs its box, because Java does not box an int literal into a Byte or a Short.
    if native_type.c_name in {"int8_t", "int16_t", "uint8_t"}:
        primitive = "byte" if native_type.c_name == "int8_t" else "short"
        return f"(java.lang.{'Byte' if primitive == 'byte' else 'Short'}) ({primitive}) {payload}" if boxed else f"({primitive}) {payload}"

    return str(payload)


def python_default(field: NativeField, members: dict[tuple[str, int], str], spelling: Callable[[NativeType], str]) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if payload is None:
        return "None"

    # A list or array is a tuple, so a constant or a shared default cannot change.
    if isinstance(field.default, CollectionValue):
        element = native_type.array_element or native_type.list_element
        assert element is not None
        items = [python_default(replace(field, type=element, default=value), members, spelling) for value in payload]
        return f"({items[0]},)" if len(items) == 1 else f"({', '.join(items)})"

    if native_type.temporal:
        assert isinstance(payload, int)

        if native_type.temporal == "date":
            day = date.fromordinal(payload + EPOCH)
            return f"polyglue_datetime.date({day.year}, {day.month}, {day.day})"

        return f"polyglue_{native_type.temporal}.PolyGlue{native_type.temporal.capitalize()}({payload})"

    # Generated Python writes double-quoted literals. Every byte is escaped, and JSON escapes are valid Python string escapes.
    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        return 'b"' + "".join(f"\\x{byte:02x}" for byte in payload) + '"'

    if isinstance(payload, bytes):
        return json.dumps(payload.decode("utf-8"), ensure_ascii=False)

    # The IDL accepts only finite float literals, and repr gives the shortest literal that reads back the same double, so a float keeps its exact value, including -0.
    if native_type.float_width:
        return repr(float_from_bits(payload, native_type.float_width))

    if native_type.nominal:
        return f"{spelling(native_type)}.{members[native_type.c_name, payload]}"

    if native_type.boolean:
        return "True" if payload else "False"

    return str(payload)


def wasm_default(field: NativeField) -> str:
    if field.default is None or field.default.payload is None:
        return "null"

    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if isinstance(field.default, CollectionValue):
        if native_type.identity[0] == "list":
            element = native_type.array_element or native_type.list_element
            assert element is not None
            items = ", ".join(wasm_default(replace(field, type=element, default=value)) for value in payload)
            return f"[{items}]"

        element = native_type.array_element
        assert element is not None
        entries = (str(int(value.payload)) if element.boolean else wasm_default(replace(field, type=element, default=value)) for value in payload)
        return f"new globalThis.{WASM_ARRAY_TYPES[element.identity[0]]}([{', '.join(entries)}])"

    if native_type.temporal:
        return f"PolyGlueDate.fromEpochDays({payload})" if native_type.temporal == "date" else f"{payload}n"

    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        return f"globalThis.Uint8Array.of({', '.join(str(byte) for byte in payload)})"

    if isinstance(payload, bytes):
        return json.dumps(payload.decode("utf-8"))

    if native_type.float_width:
        return repr(float_from_bits(payload, native_type.float_width))

    if native_type.c_name in {"int64_t", "uint64_t"}:
        return f"{payload}n"

    return str(payload).lower()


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
        return {"date": f"PolyGlueDate.fromDaysSinceEpoch({payload})", "timestamp": f"PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.parse('{payload}'))", "duration": f"PolyGlueDuration.fromNanoseconds(BigInt.parse('{payload}'))"}[native_type.temporal]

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
        return f"BigInt.parse('{payload}')"

    return str(payload).lower()


def objc_default(field: NativeField, prefix: str) -> str:
    assert field.default is not None
    payload = field.default.payload
    native_type = field.type.optional_payload or field.type

    if payload is None:
        return "nil"

    if isinstance(field.default, CollectionValue):
        if native_type.list_element is not None:
            values = ", ".join(objc_default(replace(field, type=native_type.list_element, default=value), prefix) for value in payload)
            return f"@[{values}]"

        element = native_type.array_element
        assert element is not None

        if native_type.identity[0] == "list":
            items = ("@YES" if value.payload else "@NO" for value in payload) if element.boolean else (f"@({scalar_default(replace(field, type=element, default=value))})" for value in payload)
            return f"@[{', '.join(items)}]"

        items = ", ".join(scalar_default(replace(field, type=element, default=value)) for value in payload)
        return f"polyglue::ObjcConversion<{native_type.c_name}>::toObjc({native_type.c_name}{{std::array<{element.c_name}, {len(payload)}>{{{items}}}.data(), {len(payload)}}})"

    if native_type.temporal:
        assert isinstance(payload, int)
        number = int64_literal(payload)
        return {"date": f"(PolyGlueDate *_Nonnull)[PolyGlueDate dateWithDaysSinceEpoch:{number}]", "timestamp": f"[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:{number}]", "duration": f"[PolyGlueDuration durationWithNanoseconds:{number}]"}[native_type.temporal]

    if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        assert isinstance(payload, bytes)
        escaped = "".join(f"\\x{byte:02x}" for byte in payload)
        return f'[NSData dataWithBytes:"{escaped}" length:{len(payload)}]'

    if isinstance(payload, bytes):
        escaped = "".join(f"\\x{byte:02x}" for byte in payload)
        return f'[[NSString alloc] initWithBytes:"{escaped}" length:{len(payload)} encoding:NSUTF8StringEncoding]'

    if native_type.nominal:
        value = f"static_cast<{prefix}{native_type.cpp_name}>({payload})" if not field.type.optional_payload else str(payload)
    elif native_type.boolean:
        value = "YES" if payload else "NO"
    else:
        value = scalar_default(field)

    return f"@({value})" if field.type.optional_payload else value


def float_from_bits(bits: int, width: int) -> float:
    return unpack(">f" if width == 32 else ">d", bits.to_bytes(width // 8, "big"))[0]
