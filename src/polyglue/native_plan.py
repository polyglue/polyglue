from collections.abc import Mapping
from dataclasses import dataclass, field

from polyglue.contract_fingerprint import ContractFingerprint
from polyglue.native_alias import NativeAlias
from polyglue.native_enum import NativeEnum
from polyglue.native_field import NativeField
from polyglue.native_import import NativeImport
from polyglue.native_interface import NativeInterface
from polyglue.native_note import NativeNote
from polyglue.native_operation import NativeOperation
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativePlan:
    module: tuple[str, ...]
    namespace: str
    guard: str
    value_layouts: tuple[NativeRecord | NativeType, ...]
    interfaces: tuple[NativeInterface, ...]
    enums: tuple[NativeEnum, ...]
    results: tuple[NativeType, ...]
    arrays: tuple[NativeType, ...]
    lists: tuple[NativeType, ...]
    imports: tuple[NativeImport, ...]
    fingerprints: tuple[ContractFingerprint, ...]
    streams: tuple[NativeType, ...]
    constants: tuple[NativeField, ...]
    templates: tuple[tuple[str, tuple[str, ...]], ...]
    aliases: tuple[NativeAlias, ...]
    recursive: frozenset[str] = frozenset()
    notes: Mapping[str, NativeNote] = field(default_factory=dict)
    # The C prefix of the module, which starts every C name the plan declares.
    prefix: str = ""
    # Each specialize declaration of the module as its name, the generic instance it names and whether it is public, which the manifest records.
    specializations: tuple[tuple[str, str, bool], ...] = ()

    @property
    def records(self) -> tuple[NativeRecord, ...]:
        return tuple(value for value in self.value_layouts if isinstance(value, NativeRecord))

    @property
    def optionals(self) -> tuple[NativeType, ...]:
        return tuple(value for value in self.value_layouts if isinstance(value, NativeType) and value.optional_payload is not None)

    @property
    def keyed(self) -> tuple[NativeType, ...]:
        return tuple(value for value in self.value_layouts if isinstance(value, NativeType) and value.set_key is not None)

    @property
    def record_lists(self) -> tuple[NativeType, ...]:
        return tuple(value for value in self.value_layouts if isinstance(value, NativeType) and value.record_element is not None)

    # The layouts a word glue writes a codec for, each once. A result inside a record is both a value layout and a result, and packed lists, sets and maps have codecs of their own.
    @property
    def word_codecs(self) -> tuple[NativeRecord | NativeType, ...]:
        codecs: dict[str, NativeRecord | NativeType] = {}

        for layout in (*self.value_layouts, *self.results):
            native_type = layout.type if isinstance(layout, NativeRecord) else layout

            if native_type.record_element is None and native_type.set_key is None:
                codecs.setdefault(native_type.c_name, layout)

        return tuple(codecs.values())

    # A result a record embeds comes with the value layouts, before that record, and every other result follows them.
    @property
    def trailing_results(self) -> tuple[NativeType, ...]:
        embedded = {value.c_name for value in self.value_layouts if isinstance(value, NativeType) and value.result_arguments}
        return tuple(result for result in self.results if result.c_name not in embedded)

    @property
    def enum_member_names(self) -> dict[tuple[str, int], str]:
        return {(definition.type.c_name, member.value): member.cpp_name for definition in self.enums for member in definition.members}

    # The instance and static operations of every interface, because both need the support headers of the types they carry.
    @property
    def operations(self) -> tuple[NativeOperation, ...]:
        return tuple(operation for interface in self.interfaces for operation in (*interface.operations, *interface.statics))

    @property
    def has_async(self) -> bool:
        return any(interface.has_async for interface in self.interfaces) or any(operation.async_prefix for operation in self.operations)

    # Async operations and stream items retain in place the references and DataRef owners their captured values name.
    @property
    def holds_values(self) -> bool:
        return self.has_async or bool(self.streams)

    @property
    def uses_buffers(self) -> bool:
        types = [field.type for record in self.records for field in record.fields]
        types.extend(item.type for operation in self.operations for item in operation.arguments)
        types.extend(operation.result for operation in self.operations)
        types.extend(stream.stream_element for stream in self.streams if stream.stream_element is not None)
        return any(native_type.buffer or native_type.captures_buffers for native_type in types)

    @property
    def uses_cancellation(self) -> bool:
        return any(argument.type.cancellation for operation in self.operations for argument in operation.arguments)

    @property
    def has_owned_values(self) -> bool:
        owned_constants = any((constant.type.optional_payload or constant.type).owned_name for constant in self.constants)
        return owned_constants or any(record.type.owned_name for record in self.records) or any(operation.result.owned_name or any(argument.type.owned_name for argument in operation.arguments) for operation in self.operations)

    # Imported checked types come from dependency plans, so a local record that holds one is checked too.
    def checked_types(self, imported: frozenset[str] = frozenset()) -> frozenset[str]:
        checked = set(imported)
        checked.update(enum.type.c_name for enum in self.enums)
        checked.add("polyglue_date")
        checked.update(value.c_name for value in self.optionals)

        for record in self.records:
            if record.type.variant or any(field.type.value_kind or field.type.interface or field.type.buffer or field.type.boolean or field.type.c_name in checked for field in record.fields):
                checked.add(record.type.c_name)

        return frozenset(checked)
