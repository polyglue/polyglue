from collections.abc import Callable

from polyglue_support.native_binary import NativeBinary


# The process-wide service slots, one per interface, shared by every language in the process. The interface class is the key.
class ServiceRegistry:
    # A reference that reaches whatever the slot holds at each call, so it can be taken before any language sets the service. The class has the type of a function that returns an object, because type checkers refuse an abstract class where a type is expected.
    @staticmethod
    def get[T](interface: Callable[..., T]) -> T:
        return NativeBinary.open().service_get(interface)

    @staticmethod
    def set(interface: type, implementation: object) -> None:
        NativeBinary.open().service_set(interface, implementation)

    @staticmethod
    def clear(interface: type) -> None:
        NativeBinary.open().service_clear(interface)

    @staticmethod
    def contains(interface: type) -> bool:
        return NativeBinary.open().service_contains(interface)

    # Detaches Python from the process runtime: clears the services Python set and waits until native code released every Python object it holds. Services that other languages set keep working. It fails with DRAIN_PENDING when native code still holds an object after the time limit, and another call goes on waiting. The references Python still holds fail with CLOSED_ATTACHMENT, and the next use attaches Python again.
    @staticmethod
    def close(timeout_milliseconds: int) -> None:
        NativeBinary.open().close(timeout_milliseconds)
