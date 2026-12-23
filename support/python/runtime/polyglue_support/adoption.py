from collections.abc import Callable
from typing import cast

from polyglue_support.error import PolyGlueError


# Reads one value that holds references. The reader owns each reference it is given or keeps its own reference to one it borrows. An adapter that fails is reported only after the whole value is read, so every reference has an owner that releases it.
class Adoption:
    def __init__(self, owned: bool) -> None:
        self.owned = owned
        self.failure: PolyGlueError | None = None

    @staticmethod
    def read[T](owned: bool, decode: "Callable[[Adoption], T]") -> T:
        adoption = Adoption(owned)
        value = decode(adoption)

        if adoption.failure is not None:
            raise adoption.failure

        return value

    # The value of an adapter that failed never reaches the application, because read raises the first failure instead.
    def convert[Source, Target](self, convert: Callable[[Source], Target], value: Source) -> Target:
        if self.failure is None:
            try:
                return convert(value)
            except PolyGlueError as error:
                self.failure = error

        return cast(Target, None)
