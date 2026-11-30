from dataclasses import dataclass

from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeAlias:
    c_name: str
    cpp_name: str
    type: NativeType
