from dataclasses import dataclass

from polyglue.native_interface import NativeInterface
from polyglue.native_record import NativeRecord


@dataclass(frozen=True, slots=True)
class NativePlan:
    module: tuple[str, ...]
    namespace: str
    guard: str
    records: tuple[NativeRecord, ...]
    interfaces: tuple[NativeInterface, ...]

    @property
    def has_async(self) -> bool:
        return any(interface.has_async for interface in self.interfaces)
