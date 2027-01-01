import re
from math import inf
from struct import pack, unpack

from polyglue.collection_value import SourceValue
from polyglue.native_defaults import float_from_bits
from polyglue.native_type import NativeType

CHARACTERS = {ord("\n"): "\\n", ord("\t"): "\\t", ord('"'): '\\"', ord("\\"): "\\\\"}


# A string literal of C and C++. Two question marks in a row could start a trigraph.
def c_string(payload: bytes) -> str:
    characters = (CHARACTERS.get(byte) or (chr(byte) if 0x20 <= byte < 0x7F else f"\\{byte:03o}") for byte in payload)
    return '"' + re.sub(r"(?<=\?)\?", r"\\?", "".join(characters)) + '"'


def c_scalar(native_type: NativeType, value: SourceValue, members: dict[tuple[str, int], str]) -> str:
    payload = value.payload
    assert isinstance(payload, int | bytes)

    if isinstance(payload, bytes):
        return f"{{(const uint8_t *){c_string(payload)}, {len(payload)}}}"

    if native_type.float_width:
        return c_float(native_type.float_width, payload)

    if native_type.nominal:
        return members[native_type.c_name, payload]

    return integer(native_type.c_name, int(payload))


# The shortest decimal literal that gives back the same bits, including -0.
def float_text(width: int, bits: int) -> str:
    value = float_from_bits(bits, width)
    text = repr(value) if width == 64 else next(text for digits in range(1, 10) if float_from_text(text := f"{value:.{digits}g}") == value)
    return text if any(mark in text for mark in ".e") else f"{text}.0"


def c_float(width: int, bits: int) -> str:
    text = f"{float_text(width, bits)}{'f' if width == 32 else ''}"
    return f"({text})" if text.startswith("-") else text


# The single-precision number a decimal text gives. A few digits of the largest numbers round up beyond every one of them.
def float_from_text(text: str) -> float:
    try:
        return unpack("f", pack("f", float(text)))[0]
    except OverflowError:
        return inf


def integer(c_name: str, payload: int) -> str:
    unsigned = c_name.startswith("u")
    width = int(c_name.removeprefix("u").removeprefix("int").removesuffix("_t"))

    # The smallest number of a width has no positive counterpart to negate.
    if payload == -(1 << (width - 1)):
        return f"INT{width}_MIN"

    if width == 64:
        text = f"{'UINT64_C' if unsigned else 'INT64_C'}({payload})"
    else:
        text = f"{payload}{'u' if unsigned and width == 32 else ''}"

    return f"({text})" if payload < 0 else text
