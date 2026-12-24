from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary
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

    # Tells every observer of the slot that the data of its implementation changed. The slot keeps what it holds.
    @staticmethod
    def notify(interface: type) -> None:
        ServiceRegistry.slot(interface).notify()

    @staticmethod
    def contains(interface: type) -> bool:
        return ServiceRegistry.slot(interface).contains()

    # Calls the function after every set, clear and notify of the slot, on a thread the runtime chooses, until the observation is closed. Signals carry no value and may be coalesced.
    @staticmethod
    def observe(interface: type, callback: Callable[[], None]) -> ServiceObservation:
        return ServiceRegistry.slot(interface).observe(callback)

    # Detaches Python from the process runtime: clears the services Python set, ends its observations and waits until native code released every Python object it holds. Services that other languages set keep working. It fails with DRAIN_PENDING when native code still holds an object after the time limit, and another call goes on waiting. The references Python still holds fail with CLOSED_ATTACHMENT, and the next use attaches Python again.
    @staticmethod
    def close(timeout_milliseconds: int) -> None:
        PolyGlueError.check(NativeBinary.open().host_close(timeout_milliseconds))
