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
    async_contract: bytes | None
    selector: str = ""
    # The public C function of a static operation, which an operation of the hidden statics interface backs.
    entry: str = ""
