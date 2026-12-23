from collections.abc import Buffer

from polyglue_support.error import PolyGlueError
from polyglue_support.exchange import Exchange
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import NativeReference, Token
from polyglue_support.words import Words


# Shared native bytes that several languages read and write without copying. Python fills and reads them only through explicit copies, which the runtime counts. The collector releases a buffer Python owns, and release() releases it at once.
class PolyGlueData(NativeReference):
    def __init__(self, token: Token, owned: bool) -> None:
        NativeReference.__init__(self, token, owned, NativeBinary.open().data_release)

    # New zero-filled shared storage of a size.
    @staticmethod
    def allocate(size: int) -> "PolyGlueData":
        status, token = NativeBinary.open().data_allocate(Words.checked_integer(size, 64, False))
        PolyGlueError.check(status)
        return PolyGlueData(token, True)

    # New shared storage that holds a copy of bytes, a bytearray or a memoryview.
    @staticmethod
    def copy(data: Buffer) -> "PolyGlueData":
        status, token = NativeBinary.open().data_copy(data)
        PolyGlueError.check(status)
        return PolyGlueData(token, True)

    # The copies into and out of shared storage so far, and their bytes, so a check can prove a call copied nothing.
    @staticmethod
    def copy_count() -> tuple[int, int]:
        copies, size = NativeBinary.open().data_copy_count()
        return copies, size

    @property
    def size(self) -> int:
        status, size = NativeBinary.open().data_size(self.polyglue_token)
        PolyGlueError.check(status)
        return size

    # A copy of the shared bytes.
    def to_bytes(self) -> bytes:
        status, data = NativeBinary.open().data_read(self.polyglue_token)
        PolyGlueError.check(status)
        return data

    # Copies bytes into the shared storage at an offset. Bytes past its end fail with INVALID_ARGUMENT, and storage another owner shares is read-only and fails with INVALID_STATE.
    def write(self, data: Buffer, offset: int = 0) -> None:
        PolyGlueError.check(NativeBinary.open().data_write(self.polyglue_token, Words.checked_integer(offset, 64, False), data))

    # A buffer that shares a range of these bytes.
    def slice(self, offset: int, length: int) -> "PolyGlueData":
        status, token = NativeBinary.open().data_slice(self.polyglue_token, Words.checked_integer(offset, 64, False), Words.checked_integer(length, 64, False))
        PolyGlueError.check(status)
        return PolyGlueData(token, True)

    # A reference of its own to a DataRef the caller lent a Python implementation, so the implementation may keep it after its call.
    @staticmethod
    def retained(token: Token) -> "PolyGlueData":
        status, retained = NativeBinary.open().data_retain(token)
        PolyGlueError.check(status)
        return PolyGlueData(retained, True)

    # The words of a new reference a Python implementation hands its native caller, which owns it once the call succeeds.
    @staticmethod
    def transfer(value: object, exchange: Exchange) -> list[int]:
        if not isinstance(value, PolyGlueData):
            raise TypeError(f"Expected PolyGlueData, got {type(value).__name__}")

        status, token = NativeBinary.open().data_retain(value.polyglue_token)
        PolyGlueError.check(status)
        return list(exchange.give(token, NativeBinary.open().data_release))

    # The words a call lends to native code. The buffer stays owned by its holder, which keeps it alive for the call.
    @staticmethod
    def lend(value: object) -> list[int]:
        if not isinstance(value, PolyGlueData):
            raise TypeError(f"Expected PolyGlueData, got {type(value).__name__}")

        return list(value.polyglue_token)
