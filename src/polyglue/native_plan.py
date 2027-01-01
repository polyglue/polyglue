from collections.abc import Iterable, Iterator, Mapping
from dataclasses import dataclass, field, replace

from polyglue.contract_fingerprint import ContractFingerprint
from polyglue.external_target import ExternalTarget
from polyglue.file_naming import FileNaming
from polyglue.name_words import NAME_WORDS, NameWords
from polyglue.native_alias import NativeAlias
from polyglue.native_enum import NativeEnum
from polyglue.native_field import NativeField
from polyglue.native_generic import NativeGeneric
from polyglue.native_import import NativeImport
from polyglue.native_interface import NativeInterface
from polyglue.native_note import NativeNote
from polyglue.native_operation import NativeOperation
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.source_span import SourceSpan

# The classes of the support that a generated class of the bridge derives from.
SUPPORT_BASES = frozenset({"Host", "HostCalls", "HostIdentity", "HostObject", "Proxy", "ProviderProxy", "Table"})


@dataclass(frozen=True, slots=True)
class NativePlan:
    module: tuple[str, ...]
    namespace: str
    # Each record comes after the ones it holds.
    records: tuple[NativeRecord, ...]
    optionals: tuple[NativeType, ...]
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
    # The generic records the module defines, with fields that name their parameters.
    generics: tuple[NativeGeneric, ...] = ()
    notes: Mapping[str, NativeNote] = field(default_factory=dict)
    # Where the IDL declares each declaration and member of the module, by the same keys as the notes.
    spans: Mapping[str, SourceSpan] = field(default_factory=dict)
    # The C prefix of the module, which starts every C name the plan declares.
    prefix: str = ""
    # Each specialize declaration of the module as its name, the generic instance it names and whether it is public, which the manifest records.
    specializations: tuple[tuple[str, str, bool], ...] = ()
    # The external types the module names or describes whose C++ mapping names a host type and adapter, which every C++ signature uses in place of the representation.
    cpp_adapters: Mapping[tuple[str, ...], ExternalTarget] = field(default_factory=dict)
    # The adapters of the target this plan generates, which its own language calls at the boundary.
    adapters: Mapping[tuple[str, ...], ExternalTarget] = field(default_factory=dict)
    # The representation of each external type the module describes, which the C++ adapter and the one of the target convert.
    cpp_representations: Mapping[tuple[str, ...], NativeType] = field(default_factory=dict)
    # The splitter of the target's public names, for the names a profile derives from them.
    words: NameWords = NAME_WORDS
    # The names of the files the target writes for this module.
    files: FileNaming = field(default_factory=FileNaming)
    # The Apple versions each declaration and operation needs, by C name, including those of the modules this one imports.
    availability: Mapping[str, dict[str, str]] = field(default_factory=dict)

    # Where the IDL declares a public name of the module, such as Cart, Cart.add or Cart.add.item, for an error about that name. A parameter has the place of its operation, and a name the IDL does not declare has the given place.
    def place(self, name: str, otherwise: SourceSpan) -> SourceSpan:
        parts = name.split(".")

        for end in range(len(parts), 0, -1):
            key = self.keys.get(".".join(parts[:end]))

            if key in self.spans:
                return self.spans[key]

        return otherwise

    # The key of every public name the module declares, in its notes and places.
    @property
    def keys(self) -> dict[str, str]:
        owners = [(definition.type.cpp_name, definition.type.c_name, definition.members) for definition in self.enums]
        owners += [(record.type.cpp_name, record.type.c_name, record.fields) for record in self.records]
        owners += [(interface.cpp_name, interface.c_name, (*interface.operations, *interface.statics)) for interface in self.interfaces]
        keys = {item.cpp_name: item.c_name for item in (*self.aliases, *self.constants)}

        for owner, c_name, members in owners:
            keys[owner] = c_name
            keys.update((f"{owner}.{member.cpp_name}", f"{c_name}.{member.c_name}") for member in members)

        keys.update((f"{interface.cpp_name}.{constant.cpp_name}", constant.c_name) for interface in self.interfaces for constant in interface.constants)
        return keys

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

    # The constants that interfaces group under their names.
    @property
    def interface_constants(self) -> tuple[NativeField, ...]:
        return tuple(constant for interface in self.interfaces for constant in interface.constants)

    # Every type the generated code of this module names at any depth, including the operations its interfaces inherit from another module.
    @property
    def named_types(self) -> Iterator[NativeType]:
        roots = [field.type for record in self.records for field in record.fields]
        roots.extend(argument for record in self.records for argument in record.type.generic_arguments)
        roots.extend(constant.type for constant in (*self.constants, *self.interface_constants))

        for interface in self.interfaces:
            for operation in (*interface.operations, *interface.statics, *(operation for ancestor in interface.ancestors for operation in ancestor.operations)):
                roots.append(operation.result)
                roots.extend(argument.type for argument in operation.arguments)

        return NativePlan.reached(roots)

    # The names of the members of the C++ types this module declares: fields, cases and operations, also inherited ones, and of the classes of the support that a generated class derives from. A type with one of these names is hidden inside the type that has the member.
    @property
    def member_names(self) -> frozenset[str]:
        fields = (field.cpp_name for record in self.records for field in record.fields)
        operations = (operation.cpp_name for interface in self.interfaces for owner in (interface, *interface.ancestors) for operation in (*owner.operations, *owner.statics))
        bases = (ancestor.cpp_name for interface in self.interfaces for ancestor in interface.ancestors if tuple(ancestor.identity.split(".")[:-1]) != self.module)
        return SUPPORT_BASES.union(fields, operations, bases)

    # Every type a record field or an operation names, with every type it holds.
    @property
    def held_types(self) -> tuple[NativeType, ...]:
        roots = [field.type for record in self.records for field in record.fields]
        roots.extend(root for operation in self.operations for root in (operation.result, *(argument.type for argument in operation.arguments)))
        return tuple(item for root in roots for item in NativePlan.nested(root))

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
