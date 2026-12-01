from collections.abc import Callable

from polyglue_support.reference import Token


# The references one call lends to native code. A Python implementation bound only for the call is released when the call ends.
class Exchange:
    def __init__(self, release: Callable[[Token], int]) -> None:
        self.release = release
        self.lent: list[Token] = []

    def keep(self, token: Token) -> Token:
        self.lent.append(token)
        return token

    def close(self) -> None:
        while self.lent:
            self.release(self.lent.pop())
