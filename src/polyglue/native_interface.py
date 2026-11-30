from dataclasses import dataclass

from polyglue.native_operation import NativeOperation


@dataclass(frozen=True, slots=True)
class NativeInterface:
    c_name: str
    cpp_name: str
    operations: tuple[NativeOperation, ...]
    contract: bytes
    has_async: bool
    callback: bool = False
    base: tuple[str, ...] | None = None
    ancestors: tuple[NativeInterface, ...] = ()
    identity: str = ""
