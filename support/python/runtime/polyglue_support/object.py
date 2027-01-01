import abc
from typing import Self


# The base of every interface, so an app uses an object the same way whichever language implements it.
class PolyGlueObject(abc.ABC):
    __slots__ = ()

    # Gives up an object of another language at once instead of when the collector frees it. A use after that fails with STALE_HANDLE, and calling it again does nothing. An implementation in Python has nothing to release.
    def release(self) -> None:
        return

    def __enter__(self) -> Self:
        return self

    def __exit__(self, *details: object) -> None:
        self.release()
