from dataclasses import dataclass

from polyglue.native_field import NativeField
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeRecord:
    type: NativeType
    fields: tuple[NativeField, ...]
