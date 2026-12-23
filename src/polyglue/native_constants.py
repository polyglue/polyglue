from collections.abc import Callable
from struct import unpack

from polyglue.collection_value import SourceValue
from polyglue.native_type import NativeType


def c_string(payload: bytes) -> str:
    characters = (chr(byte) if 0x20 <= byte < 0x7F and chr(byte) not in '"\\?' else f"\\{byte:03o}" for byte in payload)
    return '"' + "".join(characters) + '"'


def c_scalar(native_type: NativeType, value: SourceValue, members: dict[tuple[str, int], str]) -> str:
    payload = value.payload
    assert isinstance(payload, int | bytes)

    if isinstance(payload, bytes):
        return f"{{ (const uint8_t *){c_string(payload)}, UINT64_C({len(payload)}) }}"

    if native_type.float_width:
        return c_float(native_type.float_width, payload)

    if native_type.nominal == "enum":
        return members[native_type.c_name, payload]

    if native_type.nominal == "flags":
        return f"(({native_type.c_name})UINT32_C({payload}))"

    if native_type.boolean:
        return f"UINT8_C({int(payload)})"

    return integer(native_type.c_name, payload)


# The spelling gives the qualified C++ name of an enum or flags type, which another module can declare.
def cpp_scalar(native_type: NativeType, value: SourceValue, spelling: Callable[[NativeType], str]) -> str:
    payload = value.payload
    assert isinstance(payload, int | bytes)

    if isinstance(payload, bytes) and native_type.value_kind == "POLYGLUE_VALUE_BYTES":
        items = ", ".join(f"UINT8_C({byte})" for byte in payload)
        return f"::std::vector<::std::uint8_t>{{{items}}}"

    if isinstance(payload, bytes):
        return f"::std::string({c_string(payload)}, {len(payload)})"

    if native_type.float_width:
        return c_float(native_type.float_width, payload)

    if native_type.nominal == "enum":
        return f"static_cast<{spelling(native_type)}>({payload})"

    if native_type.nominal == "flags":
        return f"{spelling(native_type)}::fromBits(UINT32_C({payload}))"

    if native_type.boolean:
        return "true" if payload else "false"

    return integer(native_type.c_name, payload)


# The IDL accepts only finite float literals, and a hexadecimal literal keeps their exact bits, including -0.
def c_float(width: int, bits: int) -> str:
    number = unpack(">f" if width == 32 else ">d", bits.to_bytes(width // 8, "big"))[0]
    literal = number.hex() + ("f" if width == 32 else "")
    return f"({literal})" if bits >> (width - 1) else literal


def integer(c_name: str, payload: int) -> str:
    unsigned = c_name.startswith("u")
    width = int(c_name.removeprefix("u").removeprefix("int").removesuffix("_t"))
    macro = "UINT" if unsigned else "INT"

    if not unsigned and payload == -(1 << (width - 1)):
        return f"INT{width}_MIN"

    return f"{macro}{width}_C({payload})"
