from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import NativeReference, Token
from polyglue_support.status import PolyGlueStatus


# A reference to an implementation, a callback or a weak reference that Python keeps. The attachment of Python holds it, so a call through it fails with CLOSED_ATTACHMENT once Python closes. A borrowed one stays with the caller that lent it.
class HeldReference(NativeReference):
    def __init__(self, token: Token, owned: bool, release: Callable[[Token], int]) -> None:
        NativeReference.__init__(self, token, owned, release)

        if owned:
            self.polyglue_hold()

    # A reference Python cannot hold is released here.
    def polyglue_hold(self) -> None:
        status = NativeBinary.open().host_hold(self.polyglue_token)

        if status != PolyGlueStatus.OK:
            self.release()
            raise PolyGlueError(PolyGlueStatus.of(status))
