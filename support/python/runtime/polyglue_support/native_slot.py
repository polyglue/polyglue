from collections.abc import Callable
from dataclasses import dataclass

from polyglue_support.error import PolyGlueError
from polyglue_support.reference import Token
from polyglue_support.service_observation import ServiceObservation


# The functions that reach one native service slot. Generated code builds one per interface.
@dataclass(frozen=True, slots=True)
class NativeSlot:
    getter: Callable[[], object]
    setter: Callable[[object], None]
    clearer: Callable[[], None]
    notifier: Callable[[], None]
    checker: Callable[[], bool]
    observer: Callable[[Callable[[], None]], tuple[int, Token]]

    def get(self) -> object:
        return self.getter()

    def set(self, implementation: object) -> None:
        self.setter(implementation)

    def clear(self) -> None:
        self.clearer()

    def notify(self) -> None:
        self.notifier()

    def contains(self) -> bool:
        return self.checker()

    def observe(self, callback: Callable[[], None]) -> ServiceObservation:
        status, token = self.observer(callback)
        PolyGlueError.check(status)
        return ServiceObservation(token)
