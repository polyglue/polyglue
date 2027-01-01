from dataclasses import dataclass

from polyglue.native_field import NativeField
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeOperation:
    logical_name: str
    c_name: str
    cpp_name: str
    function: str
    arguments: tuple[NativeField, ...]
    result: NativeType
    async_prefix: str
    selector: str = ""
    # Swift declares the operation without throws and stops the app when it fails.
    nothrow: bool = False

    @property
    def asynchronous(self) -> bool:
        return bool(self.async_prefix)
