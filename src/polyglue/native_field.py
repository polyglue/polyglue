from dataclasses import dataclass

from polyglue.native_type import NativeType
from polyglue.scalar_value import ScalarValue


@dataclass(frozen=True, slots=True)
class NativeField:
    logical_name: str
    c_name: str
    cpp_name: str
    type: NativeType
    default: ScalarValue | None = None

    @property
    def omittable(self) -> bool:
        return self.default is not None or self.type.optional_payload is not None
