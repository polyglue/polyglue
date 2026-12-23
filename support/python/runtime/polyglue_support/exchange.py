from collections.abc import Callable
from typing import Self

from polyglue_support.reference import Token


# The references one call lends or transfers to native code. A Python implementation bound only for the call is released when the call ends, and a call that fails while it converts its values also releases the references it already transferred.
class Exchange:
    def __init__(self, release: Callable[[Token], int]) -> None:
        self.release = release
        self.lent: list[Token] = []
        self.held: list[object] = []
        self.given: list[tuple[Callable[[Token], int], Token]] = []

    def __enter__(self) -> Self:
        return self

    def __exit__(self, failure: object, *details: object) -> None:
        if failure is not None:
            for release, token in self.given:
                release(token)

        for token in self.lent:
            self.release(token)

        self.held.clear()

    def keep(self, token: Token) -> Token:
        self.lent.append(token)
        return token

    # Keeps the representation an adapter made alive for the call, because native code borrows the references it holds.
    def hold[T](self, value: T) -> T:
        self.held.append(value)
        return value

    # Records a reference native code owns once the call succeeds, with the function that releases it when the call fails first.
    def give(self, token: Token, release: Callable[[Token], int] | None = None) -> Token:
        self.given.append((release or self.release, token))
        return token
