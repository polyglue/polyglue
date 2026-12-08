from typing import Self

from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import NativeReference, Token


# Observes cooperative cancellation without the right to cancel. The collector releases a token Python owns, and release() releases it at once. A token a Python implementation receives is lent for that call, so retain() keeps observing after the call returns.
class CancellationToken(NativeReference):
    def __init__(self, token: Token, owned: bool) -> None:
        NativeReference.__init__(self, token, owned, NativeBinary.open().cancel_token_release)

    # Whether the source requested cancellation.
    @property
    def is_cancelled(self) -> bool:
        status, requested = NativeBinary.open().cancel_token_requested(self.polyglue_token)
        PolyGlueError.check(status)
        return requested

    # A token that keeps observing the same source until it is released.
    def retain(self) -> Self:
        status, retained = NativeBinary.open().cancel_token_retain(self.polyglue_token)
        PolyGlueError.check(status)
        return type(self)(retained, True)

    # The words a call lends to native code. The token stays owned by its holder, which keeps it alive for the call.
    @staticmethod
    def lend(value: object) -> list[int]:
        if not isinstance(value, CancellationToken):
            raise TypeError(f"Expected CancellationToken, got {type(value).__name__}")

        return list(value.polyglue_token)
