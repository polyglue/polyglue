from collections.abc import Callable
from typing import Self

from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus

type Token = tuple[int, int, int, int]


# A native reference held by Python. Python releases an owned reference when it collects the object, and release frees it at once. A borrowed reference lives only during the native call that lent it.
class NativeReference:
    def __init__(self, token: Token, owned: bool, release: Callable[[Token], int]) -> None:
        self.polyglue_stored_token: Token | None = token
        self.polyglue_owned = owned
        self.polyglue_release = release

    # The token of a reference that is still held. A released reference fails as a stale handle before any native call.
    @property
    def polyglue_token(self) -> Token:
        token = self.polyglue_stored_token

        if token is None:
            raise PolyGlueError(PolyGlueStatus.STALE_HANDLE)

        return token

    def release(self) -> None:
        token = self.polyglue_stored_token

        if token is None:
            return

        self.polyglue_stored_token = None

        if self.polyglue_owned:
            PolyGlueError.check(self.polyglue_release(token))

    def __enter__(self) -> Self:
        return self

    def __exit__(self, *details: object) -> None:
        self.release()

    # The collector has no caller to report a failure to, so a release status is not raised here.
    def __del__(self) -> None:
        token = self.polyglue_stored_token

        if token is not None and self.polyglue_owned:
            self.polyglue_stored_token = None
            self.polyglue_release(token)
