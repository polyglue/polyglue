from collections.abc import Iterable, Iterator, Mapping
from dataclasses import dataclass, field, replace

from polyglue.contract_fingerprint import ContractFingerprint
from polyglue.external_target import ExternalTarget
from polyglue.file_naming import FileNaming
from polyglue.name_words import NAME_WORDS, NameWords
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
    # The external types whose C++ mapping names a host type and adapter, which every C++ signature uses in place of the representation.
    cpp_adapters: Mapping[tuple[str, ...], ExternalTarget] = field(default_factory=dict)
    # The adapters of the target this plan generates, which its own language calls at the boundary.
    adapters: Mapping[tuple[str, ...], ExternalTarget] = field(default_factory=dict)
    # Set on the part of a module that one header declares, because an operation or stream in another header retains the values it declares.
    retains_values: bool = False
    # The splitter of the target's public names, for the names a profile derives from them.
    words: NameWords = NAME_WORDS
    # The names of the files the target writes for this module.
    files: FileNaming = field(default_factory=FileNaming)
    # The Apple versions each declaration and operation needs, by C name, including those of the modules this one imports.
    availability: Mapping[str, dict[str, str]] = field(default_factory=dict)

    # The headers of every host type the C++ signatures name, in a stable order.
    @property
    def cpp_host_headers(self) -> tuple[str, ...]:
        return tuple(sorted({header for mapping in self.cpp_adapters.values() for header in mapping.references}))

    # The headers of every adapter, which come after the representations they convert.
    @property
    def cpp_adapter_headers(self) -> tuple[str, ...]:
        return tuple(sorted({header for mapping in self.cpp_adapters.values() for header in mapping.adapter.references}))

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

    # The streams the managed code of this module reads and produces: its own, and those an operation inherited from another module returns.
    @property
    def served_streams(self) -> tuple[NativeType, ...]:
        served = {stream.stream: stream for stream in self.streams}

        for operation in (operation for interface in self.interfaces for ancestor in interface.ancestors for operation in ancestor.operations):
            if operation.result.stream:
                served.setdefault(operation.result.stream, operation.result)

        return tuple(served.values())

    # The lists of nominal values, sets and maps the managed code of this module packs: its own, and those an operation inherited from another module passes.
    @property
    def packed_values(self) -> tuple[NativeType, ...]:
        packed = {native_type.c_name: native_type for native_type in (*self.record_lists, *self.keyed)}

        for native_type in self.named_types:
            if native_type.record_element is not None or native_type.set_key is not None:
                packed.setdefault(native_type.c_name, native_type)

        return tuple(packed.values())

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

    # The enums and flags whose members this module can name: its own and the imported ones it uses.
    @property
    def named_enums(self) -> tuple[NativeEnum, ...]:
        return (*self.enums, *(definition for item in self.imports for definition in item.enums))

    @property
    def enum_member_names(self) -> dict[tuple[str, int], str]:
        return {(definition.type.c_name, member.value): member.cpp_name for definition in self.named_enums for member in definition.members}

    # The instance and static operations of every interface, because both need the support headers of the types they carry.
    @property
    def operations(self) -> tuple[NativeOperation, ...]:
        return tuple(operation for interface in self.interfaces for operation in (*interface.operations, *interface.statics))

    # The callbacks a record holds, with every callback their signatures name, in declaration order. C++ declares them before the records, so a record field can name them.
    @property
    def stored_callbacks(self) -> tuple[NativeInterface, ...]:
        callbacks = {interface.c_name: interface for interface in self.interfaces if interface.callback}
        pending = [item.interface for record in self.records for field in record.fields for item in NativePlan.nested(field.type) if item.callback and item.interface in callbacks]
        stored: set[str] = set()

        while pending:
            name = pending.pop()

            if name in stored:
                continue

            stored.add(name)
            invoke = callbacks[name].operations[0]
            pending.extend(item.interface for native_type in (invoke.result, *(argument.type for argument in invoke.arguments)) for item in NativePlan.nested(native_type) if item.callback and item.interface in callbacks)

        return tuple(interface for interface in self.interfaces if interface.c_name in stored)

    # The records a stored callback names by value, which C++ declares before the callbacks.
    @property
    def stored_callback_records(self) -> tuple[NativeRecord, ...]:
        names = {item.c_name for callback in self.stored_callbacks for native_type in (callback.operations[0].result, *(argument.type for argument in callback.operations[0].arguments)) for item in NativePlan.nested(native_type) if item.record}
        return tuple(record for record in self.records if record.type.c_name in names)

    # Every type the generated code of this module names at any depth, including the operations its interfaces inherit from another module.
    @property
    def named_types(self) -> Iterator[NativeType]:
        roots = [field.type for record in self.records for field in record.fields]
        roots.extend(argument for record in self.records for argument in record.type.generic_arguments)
        roots.extend(constant.type for constant in self.constants)

        for interface in self.interfaces:
            for operation in (*interface.operations, *(operation for ancestor in interface.ancestors for operation in ancestor.operations)):
                roots.append(operation.result)
                roots.extend(argument.type for argument in operation.arguments)

        return NativePlan.reached(roots)

    # The module of each container that an inherited operation passes, by its C name. The module that declares the operation converts the container in its own headers.
    @property
    def inherited_containers(self) -> dict[str, tuple[str, ...]]:
        found: dict[str, tuple[str, ...]] = {}

        for ancestor in (ancestor for interface in self.interfaces for ancestor in interface.ancestors):
            module = tuple(ancestor.identity.split(".")[:-1])
            types = NativePlan.reached(native_type for operation in ancestor.operations for native_type in (operation.result, *(argument.type for argument in operation.arguments)))
            found.update((native_type.container_name, module) for native_type in types if native_type.container_name and module != self.module)

        return found

    # The names of the members of the C++ types this module declares: fields, cases and operations, also inherited ones. A type with one of these names is hidden inside the type that has the member.
    @property
    def member_names(self) -> frozenset[str]:
        fields = (field.cpp_name for record in self.records for field in record.fields)
        operations = (operation.cpp_name for interface in self.interfaces for owner in (interface, *interface.ancestors) for operation in (*owner.operations, *owner.statics))
        bases = (ancestor.cpp_name for interface in self.interfaces for ancestor in interface.ancestors if tuple(ancestor.identity.split(".")[:-1]) != self.module)
        return frozenset((*fields, *operations, *bases))

    @property
    def declared_identities(self) -> tuple[tuple[str, ...], ...]:
        return (*(definition.type.identity for definition in self.enums), *(record.type.identity for record in self.records), *(tuple(interface.identity.split(".")) for interface in self.interfaces))

    # Every type a record field or an operation names, with every type it holds.
    @property
    def held_types(self) -> tuple[NativeType, ...]:
        roots = [field.type for record in self.records for field in record.fields]
        roots.extend(root for operation in self.operations for root in (operation.result, *(argument.type for argument in operation.arguments)))
        return tuple(item for root in roots for item in NativePlan.nested(root))

    # Converting this type in the language runs an adapter, at any depth and also inside the records of other modules, so it can fail.
    def adapts(self, native_type: NativeType, language: str) -> bool:
        adapters = self.cpp_adapters if language == "cpp" else self.adapters
        return any(item.external in adapters or language in item.adapted for item in NativePlan.nested(native_type))

    # A C++ conversion of this type fills storage that the C value borrows until the call ends: list descriptors, or a representation an adapter made.
    def stores(self, native_type: NativeType) -> bool:
        return any(item.captures_list or item.keeps_representation or (item.external in self.cpp_adapters and item.owned_name) for item in NativePlan.nested(native_type))

    def stores_any(self, arguments: Iterable[NativeField]) -> bool:
        return any(self.stores(argument.type) for argument in arguments)

    # The representation itself, which its own conversion reads.
    @staticmethod
    def unadapted(native_type: NativeType) -> NativeType:
        return replace(native_type, external=())

    # The records, variants and containers whose conversion on the target runs an adapter, by C name.
    def adapted_types(self, language: str) -> frozenset[str]:
        held = (*(record.type for record in self.records), *(replace(native_type, external=()) for native_type in self.held_types))
        return frozenset(native_type.c_name for native_type in held if self.adapts(native_type, language))

    # The representation of each external type the target's adapter converts, which the adapter makes and reads.
    @property
    def external_representations(self) -> dict[tuple[str, ...], NativeType]:
        return {native_type.external: replace(native_type, external=()) for native_type in self.held_types if native_type.external in self.adapters}

    # A type and every type it holds: optional payloads, elements, keys, map values and result branches.
    @staticmethod
    def nested(native_type: NativeType) -> tuple[NativeType, ...]:
        inner = (native_type.optional_payload, native_type.record_element, native_type.list_element, native_type.array_element, native_type.set_key, native_type.map_value, *native_type.result_arguments)
        return (native_type, *(item for child in inner if child is not None for item in NativePlan.nested(child)))

    # Every type the roots name at any depth, including the elements of a stream and the target of a weak reference, which a value does not hold.
    @staticmethod
    def reached(roots: Iterable[NativeType]) -> Iterator[NativeType]:
        for item in (item for root in roots for item in NativePlan.nested(root)):
            yield item
            yield from NativePlan.reached(inner for inner in (item.stream_element, item.weak_target) if inner is not None)

    # The interfaces that get a function that weakens them: every one with instances, because a record, a list or another module can hold a WeakRef to it.
    @property
    def weak_targets(self) -> set[str]:
        return {interface.c_name for interface in self.interfaces if not interface.pure_static and not interface.callback}

    @property
    def has_async(self) -> bool:
        return any(interface.has_async for interface in self.interfaces) or any(operation.async_prefix for operation in self.operations)

    # Async operations and stream items retain in place the references and DataRef owners their captured values name.
    @property
    def holds_values(self) -> bool:
        return self.retains_values or self.has_async or bool(self.streams)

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
