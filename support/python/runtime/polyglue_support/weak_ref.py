from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.exchange import Exchange
from polyglue_support.held_reference import HeldReference
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import NativeReference, Token
from polyglue_support.status import PolyGlueStatus

EMPTY: Token = (0, 0, 0, 0)


# Names an implementation without keeping it alive. lock() returns the implementation while some owner still holds it, or None after its last owner has gone. The collector releases the weak ticket, and release() releases it at once without affecting the implementation.
class PolyGlueWeakRef[T](HeldReference):
    def __init__(self, token: Token, owned: bool, opener: Callable[[Token], T]) -> None:
        HeldReference.__init__(self, token, owned and token != EMPTY, NativeBinary.open().weak_release)
        self.polyglue_empty = token == EMPTY
        self.polyglue_opener = opener

    # Whether this reference names no implementation at all.
    @property
    def is_empty(self) -> bool:
        return self.polyglue_empty

    # The implementation while it lives, or None after its last owner has gone.
    def lock(self) -> T | None:
        if self.polyglue_empty:
            return None

        status, owner = NativeBinary.open().weak_upgrade(self.polyglue_token)
        PolyGlueError.check(status)
        return None if owner is None else self.polyglue_opener(owner)

    # Only a reference that crosses as a native provider can be weakened. A Python implementation has no native owner, so it fails with INVALID_ARGUMENT.
    @staticmethod
    def weaken(value: object, opener: Callable[[Token], T]) -> "PolyGlueWeakRef[T]":
        if not isinstance(value, NativeReference):
            raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT)

        status, weak = NativeBinary.open().weak_weaken(value.polyglue_token)
        PolyGlueError.check(status)
        return PolyGlueWeakRef(weak, True, opener)

    # A weak ticket of its own for one a native caller lent a Python implementation, so the implementation may keep it after its call.
    @staticmethod
    def retained(token: Token, opener: Callable[[Token], T]) -> "PolyGlueWeakRef[T]":
        if token == EMPTY:
            return PolyGlueWeakRef(token, False, opener)

        status, weak = NativeBinary.open().weak_retain(token)
        PolyGlueError.check(status)
        return PolyGlueWeakRef(weak, True, opener)

    # The words of a new weak ticket a Python implementation hands its native caller, which owns it once the call succeeds.
    @staticmethod
    def transfer(value: object, exchange: Exchange) -> list[int]:
        if not isinstance(value, PolyGlueWeakRef):
            raise TypeError(f"Expected PolyGlueWeakRef, got {type(value).__name__}")

        if value.polyglue_empty:
            return list(EMPTY)

        status, weak = NativeBinary.open().weak_retain(value.polyglue_token)
        PolyGlueError.check(status)
        return list(exchange.give(weak, NativeBinary.open().weak_release))

    # The words a call lends to native code. The weak reference stays owned by its holder, which keeps it alive for the call.
    @staticmethod
    def lend(value: object) -> list[int]:
        if not isinstance(value, PolyGlueWeakRef):
            raise TypeError(f"Expected PolyGlueWeakRef, got {type(value).__name__}")

        return list(value.polyglue_token)
