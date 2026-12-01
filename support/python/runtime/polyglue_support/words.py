import math
import struct

from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus

WORD_MASK = (1 << 64) - 1


# Converts Python values to the 64-bit words and byte slots the native glue reads, and back. A wrong type raises TypeError and a value out of range raises PolyGlueError, because typing never replaces boundary validation.
class Words:
    @staticmethod
    def encode_bool(value: object) -> int:
        if not isinstance(value, bool):
            raise TypeError(f"Expected bool, got {type(value).__name__}")

        return int(value)

    @staticmethod
    def decode_bool(word: int) -> bool:
        if word not in (0, 1):
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        return word == 1

    @staticmethod
    def encode_integer(value: object, width: int, signed: bool) -> int:
        if not isinstance(value, int) or isinstance(value, bool):
            raise TypeError(f"Expected int, got {type(value).__name__}")

        low, high = Words.integer_range(width, signed)

        if not low <= value <= high:
            raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT)

        return value & WORD_MASK

    @staticmethod
    def decode_integer(word: int, width: int, signed: bool) -> int:
        value = word & ((1 << width) - 1)

        if signed and value >= 1 << (width - 1):
            value -= 1 << width

        return value

    @staticmethod
    def integer_range(width: int, signed: bool) -> tuple[int, int]:
        if signed:
            return -(1 << (width - 1)), (1 << (width - 1)) - 1

        return 0, (1 << width) - 1

    # A float32 must be exactly representable, so a value is never rounded silently.
    @staticmethod
    def encode_float(value: object, width: int) -> int:
        if not isinstance(value, float | int) or isinstance(value, bool):
            raise TypeError(f"Expected float, got {type(value).__name__}")

        number = float(value)

        if width == 64:
            return struct.unpack("<Q", struct.pack("<d", number))[0]

        try:
            packed = struct.pack("<f", number)
        except OverflowError as error:
            raise PolyGlueError(PolyGlueStatus.PRECISION_LOSS) from error

        if not math.isnan(number) and struct.unpack("<f", packed)[0] != number:
            raise PolyGlueError(PolyGlueStatus.PRECISION_LOSS)

        return struct.unpack("<I", packed)[0]

    @staticmethod
    def decode_float(word: int, width: int) -> float:
        if width == 64:
            return struct.unpack("<d", struct.pack("<Q", word & WORD_MASK))[0]

        return struct.unpack("<f", struct.pack("<I", word & 0xFFFFFFFF))[0]

    @staticmethod
    def encode_text(value: object) -> bytes:
        if not isinstance(value, str):
            raise TypeError(f"Expected str, got {type(value).__name__}")

        try:
            return value.encode("utf-8")
        except UnicodeEncodeError as error:
            raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT) from error

    @staticmethod
    def decode_text(data: bytes | None) -> str:
        if data is None:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        try:
            return data.decode("utf-8")
        except UnicodeDecodeError as error:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR) from error

    # Mutable bytes-like input is copied, so a later change of the caller's buffer never reaches native code.
    @staticmethod
    def encode_bytes(value: object) -> bytes:
        if not isinstance(value, bytes | bytearray | memoryview):
            raise TypeError(f"Expected bytes, got {type(value).__name__}")

        return bytes(value)

    @staticmethod
    def decode_bytes(data: bytes | None) -> bytes:
        if data is None:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        return data

    @staticmethod
    def decode_tag(word: int, cases: int) -> int:
        if word >= cases:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        return word
