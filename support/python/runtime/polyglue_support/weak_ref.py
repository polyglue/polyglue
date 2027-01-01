from polyglue_support.native_binary import NativeBinary
from polyglue_support.native_object import NativeObject


# Names an implementation without keeping it alive. Releasing it never affects the implementation.
class PolyGlueWeakRef[T](NativeObject):
    __slots__ = ()

    # Only an object of another language has a native owner to weaken. A Python implementation fails with INVALID_ARGUMENT, and weakref.ref serves it.
    def __init__(self, target: T) -> None:
        self.polyglue_handle = NativeBinary.open().weak_create(target)

    # The implementation while some owner still holds it, or None after its last owner has gone.
    def lock(self) -> T | None:
        return NativeBinary.open().weak_lock(self)
