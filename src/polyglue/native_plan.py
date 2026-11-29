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
