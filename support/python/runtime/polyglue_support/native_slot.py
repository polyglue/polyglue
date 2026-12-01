from collections.abc import Callable
from dataclasses import dataclass


# The functions that reach one native service slot. Generated code builds one per interface.
@dataclass(frozen=True, slots=True)
class NativeSlot:
    getter: Callable[[], object]
    setter: Callable[[object], None]
    clearer: Callable[[], None]
    checker: Callable[[], bool]

    def get(self) -> object:
        return self.getter()

    def set(self, implementation: object) -> None:
        self.setter(implementation)

    def clear(self) -> None:
        self.clearer()

    def contains(self) -> bool:
        return self.checker()
