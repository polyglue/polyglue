from dataclasses import dataclass

from polyglue.native_field import NativeField
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeRecord:
    type: NativeType
    fields: tuple[NativeField, ...]

    @property
    def has_defaults(self) -> bool:
        return any(field.default is not None for field in self.fields)

    @property
    def omittable_fields(self) -> tuple[NativeField, ...]:
        return tuple(field for field in self.fields if field.omittable)

    @property
    def cpp_constructor_fields(self) -> tuple[NativeField, ...]:
        if not self.has_defaults:
            return self.fields

        return tuple(sorted(self.fields, key=lambda field: field.omittable))
