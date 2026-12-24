from collections.abc import Iterable

from polyglue.canonical_encoding import CanonicalValue, canonical_bytes, canonical_digest
from polyglue.collection_value import SourceValue
from polyglue.contract_node import ContractNode
from polyglue.native_enum import NativeEnum
from polyglue.native_field import NativeField
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.scalar_value import ScalarValue


# The ABI of a module is the same for every target, because names, packages and languages never enter it.
def module_abi(plan: NativePlan) -> bytes:
    declarations = tuple((fingerprint.identity, fingerprint.abi) for fingerprint in plan.fingerprints)
    return canonical_digest("abi.module", (plan.module, declarations))


def contract_words(plan: NativePlan) -> tuple[int, ...]:
    digest = module_abi(plan)
    return tuple(int.from_bytes(digest[index : index + 8], "little") for index in range(0, len(digest), 8))


def async_contract(interface_abi: bytes, ordinal: int) -> bytes:
    return canonical_digest("abi.async-operation", (interface_abi, ordinal))


def record_node(record: NativeRecord) -> ContractNode:
    fields = record.fields
    semantic = tuple((field.logical_name, semantic_type(field.type), canonical_value(field.default)) for field in fields)
    abi = tuple(abi_type(field.type) for field in fields)
    public = (record.type.c_name, record.type.cpp_name, tuple((field.c_name, field.cpp_name, public_type(field.type)) for field in fields))
    return ContractNode(record.type.identity, "variant" if record.type.variant else "record", semantic, abi, public, referenced_identities(field.type for field in fields))


def constant_node(identity: tuple[str, ...], constant: NativeField) -> ContractNode:
    semantic = (semantic_type(constant.type), canonical_value(constant.default))
    public = (constant.c_name, constant.cpp_name, public_type(constant.type))
    return ContractNode(identity, "constant", semantic, abi_type(constant.type), public, referenced_identities((constant.type,)))


def enum_node(definition: NativeEnum) -> ContractNode:
    semantic = tuple(sorted(((member.logical_name, member.value) for member in definition.members), key=canonical_bytes))
    abi = "uint32_t" if definition.flags else "int32_t"
    public = (definition.type.c_name, definition.type.cpp_name, tuple(sorted(((member.c_name, member.cpp_name) for member in definition.members), key=canonical_bytes)))
    return ContractNode(definition.type.identity, definition.type.nominal, semantic, abi, public, frozenset())


def interface_node(identity: tuple[str, ...], c_name: str, cpp_name: str, operations: Iterable[NativeOperation], kind: str, base: tuple[str, ...] | None = None) -> ContractNode:
    operations = tuple(operation for operation in operations)
    # A base entry is added only for a derived interface, so the digests of interfaces without a base do not change.
    inherited: tuple[CanonicalValue, ...] = () if base is None else (("base", base),)
    semantic = inherited + tuple((operation.logical_name, bool(operation.async_prefix), tuple((semantic_type(argument.type), argument.type.lifetime) for argument in operation.arguments), semantic_type(operation.result)) for operation in operations)
    abi = inherited + tuple((bool(operation.async_prefix), tuple(abi_type(argument.type) for argument in operation.arguments), abi_type(operation.result)) for operation in operations)
    public = (c_name, cpp_name, *inherited, tuple((operation.c_name, operation.cpp_name, operation.function, operation.async_prefix, tuple(public_type(argument.type) for argument in operation.arguments), public_type(operation.result)) for operation in operations))
    types = [operation.result for operation in operations] + [argument.type for operation in operations for argument in operation.arguments]
    references = referenced_identities(types) | ({base} if base is not None else set())
    return ContractNode(identity, kind, semantic, abi, public, frozenset(references))


def semantic_type(native_type: NativeType) -> CanonicalValue:
    if native_type.result_arguments:
        success, error = native_type.result_arguments
        return ("result", semantic_type(success), semantic_type(error))

    if native_type.optional_payload is not None:
        return ("optional", semantic_type(native_type.optional_payload))

    if native_type.stream_element is not None:
        return ("stream", semantic_type(native_type.stream_element))

    if native_type.weak_target is not None:
        return ("weak", semantic_type(native_type.weak_target))

    if native_type.map_value is not None:
        return ("map", semantic_type(native_type.set_key), semantic_type(native_type.map_value))

    element = native_type.array_element or native_type.list_element or native_type.record_element or native_type.set_key

    if element is not None:
        return (native_type.identity[0], semantic_type(element))

    if native_type.record or native_type.nominal or native_type.interface:
        return ("reference", native_type.identity)

    return ("builtin", native_type.identity[0])


def abi_type(native_type: NativeType) -> CanonicalValue:
    if native_type.result_arguments:
        success, error = native_type.result_arguments
        return ("result", abi_type(success), abi_type(error))

    if native_type.optional_payload is not None:
        return ("optional", abi_type(native_type.optional_payload))

    if native_type.stream_element is not None:
        return ("stream", abi_type(native_type.stream_element))

    if native_type.weak_target is not None:
        return ("weak", abi_type(native_type.weak_target))

    if native_type.map_value is not None:
        return ("map", abi_type(native_type.set_key), abi_type(native_type.map_value))

    if native_type.set_key is not None:
        return ("set", abi_type(native_type.set_key))

    if native_type.record_element is not None:
        return ("list", abi_type(native_type.record_element))

    element = native_type.array_element or native_type.list_element

    if element is not None:
        return (native_type.value_kind, abi_type(element))

    if native_type.record or native_type.nominal or native_type.interface:
        return ("reference", native_type.identity)

    return (native_type.c_name, native_type.value_kind)


def public_type(native_type: NativeType) -> CanonicalValue:
    return (native_type.c_name, native_type.cpp_name)


def referenced_identities(types: Iterable[NativeType]) -> frozenset[tuple[str, ...]]:
    return frozenset(native_type.identity for native_type in NativePlan.reached(types) if native_type.record or native_type.nominal or native_type.interface)


def canonical_value(value: SourceValue | None) -> CanonicalValue:
    if value is None:
        return None

    if isinstance(value, ScalarValue):
        return ("scalar", value.identity, value.optional, value.payload)

    if value.payload is None:
        return ("collection", value.kind, value.optional, None)

    items = []

    for item in value.payload:
        # Native lowering accepts only scalar sequence defaults, so a map entry pair cannot reach this point.
        assert not isinstance(item, tuple)
        items.append(canonical_value(item))

    return ("collection", value.kind, value.optional, tuple(items))
