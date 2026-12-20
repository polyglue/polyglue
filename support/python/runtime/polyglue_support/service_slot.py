from collections.abc import Callable
from typing import Protocol

from polyglue_support.service_observation import ServiceObservation


# The service slot of one interface, which the generated code attaches to the interface class.
class ServiceSlot(Protocol):
    def get(self) -> object: ...

    def set(self, implementation: object) -> None: ...

    def clear(self) -> None: ...

    def contains(self) -> bool: ...

    def observe(self, callback: Callable[[], None]) -> ServiceObservation: ...
