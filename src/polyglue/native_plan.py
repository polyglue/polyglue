from dataclasses import dataclass

from polyglue.native_interface import NativeInterface
from polyglue.native_record import NativeRecord


@dataclass(frozen=True, slots=True)
class NativePlan:
    module: tuple[str, ...]
    namespace: str
    guard: str
    records: tuple[NativeRecord, ...]
    interfaces: tuple[NativeInterface, ...]

    @property
    def has_async(self) -> bool:
        return any(interface.has_async for interface in self.interfaces)

    @property
    def has_bool(self) -> bool:
        if self.boolean_records:
            return True

        return any(operation.result.boolean or any(argument.type.boolean for argument in operation.arguments) for interface in self.interfaces for operation in interface.operations)

    @property
    def boolean_records(self) -> set[str]:
        checked: set[str] = set()

        for record in self.records:
            if any(field.type.boolean or field.type.c_name in checked for field in record.fields):
                checked.add(record.type.c_name)

        return checked
