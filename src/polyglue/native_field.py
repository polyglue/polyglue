from dataclasses import dataclass

from polyglue.collection_value import SourceValue
from polyglue.native_names import camel_from_snake
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeField:
    logical_name: str
    c_name: str
    cpp_name: str
    type: NativeType
    default: SourceValue | None = None

    @property
    def c_member(self) -> str:
        return camel_from_snake(self.c_name)

    @property
    def omittable(self) -> bool:
        return self.default is not None or self.type.optional_payload is not None
