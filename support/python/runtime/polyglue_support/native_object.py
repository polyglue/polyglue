from polyglue_support.native_binary import NativeBinary
from polyglue_support.object import PolyGlueObject


# An object that native code owns: an implementation of another language, a callback, a shared buffer or a weak reference.
class NativeObject(PolyGlueObject):
    __slots__ = ("polyglue_handle",)

    polyglue_handle: object

    def release(self) -> None:
        NativeBinary.open().release(self)
