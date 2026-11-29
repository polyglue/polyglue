from dataclasses import dataclass

from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeField:
    logical_name: str
    c_name: str
    cpp_name: str
    type: NativeType
