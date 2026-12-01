from collections.abc import Callable
from typing import Self

from polyglue_support.error import PolyGlueError

type Token = tuple[int, int, int, int]


# A native reference held by Python. An owned reference is released once, by close, by leaving a with block or when Python collects it. A borrowed reference lives only during the native call that lent it.
class NativeReference:
    def __init__(self, token: Token, owned: bool, release: Callable[[Token], int]) -> None:
        self.polyglue_token = token
        self.polyglue_owned = owned
        self.polyglue_release = release

    def close(self) -> None:
        if not self.polyglue_owned:
            return

        self.polyglue_owned = False
        PolyGlueError.check(self.polyglue_release(self.polyglue_token))

    def __enter__(self) -> Self:
        return self

    def __exit__(self, *details: object) -> None:
        self.close()

    def __del__(self) -> None:
        if self.polyglue_owned:
            self.polyglue_owned = False
            self.polyglue_release(self.polyglue_token)
