import collections.abc
import datetime
import enum
import math
import struct
import types
import uuid

from polyglue_support.duration import PolyGlueDuration
from polyglue_support.error import PolyGlueError
from polyglue_support.failure import Failure
from polyglue_support.status import PolyGlueStatus
from polyglue_support.success import Success
from polyglue_support.timestamp import PolyGlueTimestamp

WORD_MASK = (1 << 64) - 1
# The largest value the native side accepts in one byte slot, so a list never asks for more.
MAX_VALUE_BYTES = 64 * 1024 * 1024
# The ordinal of 1970-01-01, so a date crosses as its days since the epoch.
EPOCH_ORDINAL = datetime.date(1970, 1, 1).toordinal()


# Converts Python values to the 64-bit words and byte slots the native glue reads, and back. A wrong type raises TypeError and a value out of range raises PolyGlueError, because typing never replaces boundary validation.
class Words:
    # The error of a value of another type than its declaration.
    @staticmethod
    def mismatch(expected: str, value: object) -> TypeError:
        return TypeError(f"Expected {expected}, got {type(value).__name__}")

    # A word that names no member, or a flag the declaration lacks, is an invalid descriptor.
    @staticmethod
    def decode_enum[T: enum.Enum](declared: type[T], word: int, signed: bool) -> T:
        try:
            return declared(Words.decode_integer(word, 32, signed))
        except ValueError as error:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR) from error

    @staticmethod
    def encode_bool(value: object) -> int:
        return int(Words.checked_bool(value))

    @staticmethod
    def checked_bool(value: object) -> bool:
        if not isinstance(value, bool):
            raise Words.mismatch("bool", value)

        return value

    @staticmethod
    def decode_bool(word: int) -> bool:
        if word not in (0, 1):
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        return word == 1

    @staticmethod
    def encode_integer(value: object, width: int, signed: bool) -> int:
        return Words.checked_integer(value, width, signed) & WORD_MASK

    @staticmethod
    def checked_integer(value: object, width: int, signed: bool) -> int:
        if not isinstance(value, int) or isinstance(value, bool):
            raise Words.mismatch("int", value)

        low, high = Words.integer_range(width, signed)

        if not low <= value <= high:
            raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT)

        return value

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

    @staticmethod
    def encode_float(value: object, width: int) -> int:
        number = Words.checked_float(value, width)

        if width == 64:
            return struct.unpack("<Q", struct.pack("<d", number))[0]

        return struct.unpack("<I", struct.pack("<f", number))[0]

    # A float32 must be exactly representable, so a value is never rounded silently.
    @staticmethod
    def checked_float(value: object, width: int) -> float:
        if not isinstance(value, float | int) or isinstance(value, bool):
            raise Words.mismatch("float", value)

        try:
            number = float(value)
        except OverflowError as error:
            raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT, "The integer is outside the range of a float") from error

        if width == 64:
            return number

        try:
            packed = struct.pack("<f", number)
        except OverflowError as error:
            raise PolyGlueError(PolyGlueStatus.PRECISION_LOSS) from error

        if not math.isnan(number) and struct.unpack("<f", packed)[0] != number:
            raise PolyGlueError(PolyGlueStatus.PRECISION_LOSS)

        return number

    @staticmethod
    def decode_float(word: int, width: int) -> float:
        if width == 64:
            return struct.unpack("<d", struct.pack("<Q", word & WORD_MASK))[0]

        return struct.unpack("<f", struct.pack("<I", word & 0xFFFFFFFF))[0]

    @staticmethod
    def encode_text(value: object) -> bytes:
        if not isinstance(value, str):
            raise Words.mismatch("str", value)

        try:
            return Words.bounded(value.encode("utf-8"))
        except UnicodeEncodeError as error:
            raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT) from error

    @staticmethod
    def bounded(data: bytes) -> bytes:
        if len(data) > MAX_VALUE_BYTES:
            raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT, f"A text or bytes value holds at most {MAX_VALUE_BYTES} bytes")

        return data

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
            raise Words.mismatch("bytes", value)

        return Words.bounded(bytes(value))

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

    # A datetime is also a date, but it names an instant, so only a plain date crosses as a calendar day.
    @staticmethod
    def encode_date(value: object) -> int:
        if not isinstance(value, datetime.date) or isinstance(value, datetime.datetime):
            raise Words.mismatch("date", value)

        return (value.toordinal() - EPOCH_ORDINAL) & WORD_MASK

    # Native dates cover the years 1 to 9999, the same as Python's, so another day count is an invalid descriptor.
    @staticmethod
    def decode_date(word: int) -> datetime.date:
        ordinal = Words.decode_integer(word, 64, True) + EPOCH_ORDINAL

        if not datetime.date.min.toordinal() <= ordinal <= datetime.date.max.toordinal():
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        return datetime.date.fromordinal(ordinal)

    @staticmethod
    def encode_timestamp(value: object) -> int:
        if not isinstance(value, PolyGlueTimestamp):
            raise Words.mismatch("PolyGlueTimestamp", value)

        return value.microseconds & WORD_MASK

    @staticmethod
    def decode_timestamp(word: int) -> PolyGlueTimestamp:
        return PolyGlueTimestamp(Words.decode_integer(word, 64, True))

    @staticmethod
    def encode_duration(value: object) -> int:
        if not isinstance(value, PolyGlueDuration):
            raise Words.mismatch("PolyGlueDuration", value)

        return value.nanoseconds & WORD_MASK

    @staticmethod
    def decode_duration(word: int) -> PolyGlueDuration:
        return PolyGlueDuration(Words.decode_integer(word, 64, True))

    # A uuid crosses as two words, bytes 0 to 7 and then 8 to 15, each most significant byte first.
    @staticmethod
    def encode_uuid(value: object) -> tuple[int, int]:
        if not isinstance(value, uuid.UUID):
            raise Words.mismatch("UUID", value)

        return value.int >> 64, value.int & WORD_MASK

    @staticmethod
    def decode_uuid(high: int, low: int) -> uuid.UUID:
        return uuid.UUID(int=((high & WORD_MASK) << 64) | (low & WORD_MASK))

    # A list or tuple crosses. Text, bytes and other iterables are rejected, so a string never turns into a list of characters.
    @staticmethod
    def sequence(value: object) -> list | tuple:
        if not isinstance(value, list | tuple):
            raise Words.mismatch("list or tuple", value)

        return value

    # A scalar array crosses as its elements in native byte order. Each element is checked by the converter of its type before it is packed.
    @staticmethod
    def encode_array(value: object, convert: collections.abc.Callable[[object], int | float], code: str) -> bytes:
        items = [convert(item) for item in Words.sequence(value)]

        if len(items) * struct.calcsize(f"={code}") > MAX_VALUE_BYTES:
            raise PolyGlueError(PolyGlueStatus.RESOURCE_EXHAUSTED)

        return struct.pack(f"={len(items)}{code}", *items)

    # The optional converter checks each element, because not every native word is a bool, enum or flags value.
    @staticmethod
    def decode_array(data: bytes | None, code: str, convert: collections.abc.Callable[[int], object] | None = None) -> tuple:
        packed = Words.decode_bytes(data)
        width = struct.calcsize(f"={code}")

        if len(packed) % width != 0:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        items = struct.unpack(f"={len(packed) // width}{code}", packed)
        return items if convert is None else tuple(convert(item) for item in items)

    @staticmethod
    def encode_text_list(value: object) -> bytes:
        return Words.pack([Words.encode_text(item) for item in Words.sequence(value)])

    @staticmethod
    def decode_text_list(data: bytes | None) -> tuple[str, ...]:
        return tuple(Words.decode_text(item) for item in Words.unpack(data))

    @staticmethod
    def encode_byte_list(value: object) -> bytes:
        return Words.pack([Words.encode_bytes(item) for item in Words.sequence(value)])

    @staticmethod
    def decode_byte_list(data: bytes | None) -> tuple[bytes, ...]:
        return Words.unpack(data)

    # A packed list is a little-endian count, the end offset of every element and then the element bytes.
    @staticmethod
    def pack(items: list[bytes]) -> bytes:
        table = [len(items)]
        end = 0

        for item in items:
            end += len(item)
            table.append(end)

        if (len(table) * 8) + end > MAX_VALUE_BYTES:
            raise PolyGlueError(PolyGlueStatus.RESOURCE_EXHAUSTED)

        return struct.pack(f"<{len(table)}Q", *table) + b"".join(items)

    @staticmethod
    def unpack(data: bytes | None) -> tuple[bytes, ...]:
        packed = Words.decode_bytes(data)

        if len(packed) < 8:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        count = struct.unpack_from("<Q", packed)[0]
        start = (count + 1) * 8

        if start > len(packed):
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        ends = struct.unpack_from(f"<{count}Q", packed, 8)
        items = []
        previous = 0

        for end in ends:
            if end < previous or start + end > len(packed):
                raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

            items.append(packed[start + previous : start + end])
            previous = end

        return tuple(items)

    # A list of records, optionals or other composite elements packs, in the layout of polyglue::detail::RecordListWords, the count and then each element's words and the size and bytes of each of its byte slots, with an absent slot as the largest word.
    @staticmethod
    def pack_records(items: collections.abc.Iterable[object], width: int, slots: tuple[int, ...], write: collections.abc.Callable[[object, list[int], list[bytes | None]], None]) -> bytes:
        elements = list(items)
        packed = [struct.pack("<Q", len(elements))]
        size = 8

        for item in elements:
            words = [0] * width
            values: list[bytes | None] = [None] * (width if slots else 0)
            write(item, words, values)
            packed.append(struct.pack(f"<{width}Q", *(word & WORD_MASK for word in words)))
            size += 8 * width

            for slot in slots:
                data = values[slot]
                packed.append(struct.pack("<Q", WORD_MASK if data is None else len(data)))
                packed.append(data or b"")
                size += 8 + (0 if data is None else len(data))

            if size > MAX_VALUE_BYTES:
                raise PolyGlueError(PolyGlueStatus.RESOURCE_EXHAUSTED)

        return b"".join(packed)

    @staticmethod
    def unpack_records(data: bytes | None, width: int, slots: tuple[int, ...], read: collections.abc.Callable[[list[int], list[bytes | None]], object]) -> list[object]:
        packed = Words.decode_bytes(data)
        position = 0

        def next_word() -> int:
            nonlocal position

            if len(packed) - position < 8:
                raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

            position += 8
            return struct.unpack_from("<Q", packed, position - 8)[0]

        count = next_word()
        smallest = 8 * (width + len(slots))
        # An element of no words and no slots takes no bytes, so its count is bounded like the elements of any other list.
        limit = (len(packed) - position) // smallest if smallest else MAX_VALUE_BYTES // 16

        if count > limit:
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        items = []

        for _ in range(count):
            words = [next_word() for _ in range(width)]
            values: list[bytes | None] = [None] * (width if slots else 0)

            for slot in slots:
                size = next_word()

                if size == WORD_MASK:
                    continue

                if size > len(packed) - position:
                    raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

                values[slot] = packed[position : position + size]
                position += size

            items.append(read(words, values))

        return items

    # A set crosses from any set, so a mutable set the caller changes later never reaches native code.
    @staticmethod
    def set_items(value: object) -> list[object]:
        if not isinstance(value, collections.abc.Set):
            raise Words.mismatch("set", value)

        return list(value)

    @staticmethod
    def map_items(value: object) -> list[tuple[object, object]]:
        if not isinstance(value, collections.abc.Mapping):
            raise Words.mismatch("mapping", value)

        return list(value.items())

    # A key native code sends twice is an invalid descriptor, never a silently smaller set or map.
    @staticmethod
    def distinct_set(items: list[object]) -> frozenset:
        keys = frozenset(items)

        if len(keys) != len(items):
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        return keys

    @staticmethod
    def distinct_map(entries: list[object]) -> types.MappingProxyType:
        by_key = dict(entries)

        if len(by_key) != len(entries):
            raise PolyGlueError(PolyGlueStatus.INVALID_DESCRIPTOR)

        return types.MappingProxyType(by_key)

    # A Result crosses as its tag word, 0 for success and 1 for failure, followed by the payload of that branch.
    @staticmethod
    def result_branch(value: object) -> tuple[int, object]:
        if isinstance(value, Success):
            return 0, value.value

        if isinstance(value, Failure):
            return 1, value.error

        raise Words.mismatch("Success or Failure", value)
