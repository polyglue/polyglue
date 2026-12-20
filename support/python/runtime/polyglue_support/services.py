from collections.abc import Callable

from polyglue_support.service_observation import ServiceObservation
from polyglue_support.service_slot import ServiceSlot


# The process-wide service slots, one per interface, shared by every language in the process. The interface class is the key.
class ServiceRegistry:
    @staticmethod
    def slot(interface: type) -> ServiceSlot:
        slot = getattr(interface, "polyglue_service", None)

        if slot is None:
            raise TypeError(f"{interface.__name__} is not a PolyGlue interface with a service slot")

        return slot

    @staticmethod
    def get[T](interface: type[T]) -> T:
        return ServiceRegistry.slot(interface).get()

    @staticmethod
    def set[T](interface: type[T], implementation: T) -> None:
        ServiceRegistry.slot(interface).set(implementation)

    @staticmethod
    def clear(interface: type) -> None:
        ServiceRegistry.slot(interface).clear()

    @staticmethod
    def contains(interface: type) -> bool:
        return ServiceRegistry.slot(interface).contains()

    # Calls the function after every set, clear and notify of the slot, on a thread the runtime chooses, until the observation is closed. Signals carry no value and may be coalesced.
    @staticmethod
    def observe(interface: type, callback: Callable[[], None]) -> ServiceObservation:
        return ServiceRegistry.slot(interface).observe(callback)
