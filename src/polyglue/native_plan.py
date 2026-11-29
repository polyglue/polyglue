from dataclasses import dataclass

from polyglue.native_enum import NativeEnum
from polyglue.native_interface import NativeInterface
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativePlan:
    module: tuple[str, ...]
    namespace: str
    guard: str
    records: tuple[NativeRecord, ...]
    interfaces: tuple[NativeInterface, ...]
    enums: tuple[NativeEnum, ...]
    results: tuple[NativeType, ...]

    @property
    def has_async(self) -> bool:
        return any(interface.has_async for interface in self.interfaces)

    @property
    def has_owned_values(self) -> bool:
        return any(record.type.owned_name for record in self.records) or any(operation.result.owned_name or any(argument.type.owned_name for argument in operation.arguments) for interface in self.interfaces for operation in interface.operations)

    @property
    def checked_types(self) -> set[str]:
        checked = {enum.type.c_name for enum in self.enums}

        for record in self.records:
            if any(field.type.value_kind or field.type.boolean or field.type.c_name in checked for field in record.fields):
                checked.add(record.type.c_name)

        return checked
