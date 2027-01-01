from collections.abc import Buffer

from polyglue_support.native_binary import NativeBinary
from polyglue_support.native_object import NativeObject


# Shared native bytes that several languages read and write without copying. Python fills and reads them only through explicit copies, which the runtime counts.
class PolyGlueData(NativeObject):
    __slots__ = ()

    # New zero-filled shared storage of a size.
    @staticmethod
    def allocate(size: int) -> "PolyGlueData":
        return NativeBinary.open().data_allocate(size)

    # New shared storage that holds a copy of bytes, a bytearray or a memoryview.
    @staticmethod
    def copy(data: Buffer) -> "PolyGlueData":
        return NativeBinary.open().data_copy(data)

    # The copies into and out of shared storage so far, and their bytes, so a check can prove a call copied nothing.
    @staticmethod
    def copy_count() -> tuple[int, int]:
        return NativeBinary.open().data_copy_count()

    @property
    def size(self) -> int:
        return NativeBinary.open().data_size(self)

    # A copy of the shared bytes.
    def to_bytes(self) -> bytes:
        return NativeBinary.open().data_read(self)

    # Copies bytes into the shared storage at an offset. Bytes past its end fail with INVALID_ARGUMENT, and storage another owner shares is read-only and fails with INVALID_STATE.
    def write(self, data: Buffer, offset: int = 0) -> None:
        NativeBinary.open().data_write(self, data, offset)

    # A buffer that shares a range of these bytes.
    def slice(self, offset: int, length: int) -> "PolyGlueData":
        return NativeBinary.open().data_slice(self, offset, length)
