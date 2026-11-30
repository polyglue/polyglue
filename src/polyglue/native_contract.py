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


def contract_words(plan: NativePlan) -> tuple[int, ...]:
    declarations = tuple((fingerprint.identity, fingerprint.abi) for fingerprint in plan.fingerprints)
    digest = canonical_digest("abi.module", (plan.module, declarations))
    return tuple(int.from_bytes(digest[index : index + 8], "little") for index in range(0, len(digest), 8))


def async_contract(interface_abi: bytes, ordinal: int) -> bytes:
    return canonical_digest("abi.async-operation", (interface_abi, ordinal))


def record_node(record: NativeRecord) -> ContractNode:
    fields = record.fields
    semantic = tuple((field.logical_name, _semantic_type(field.type), _value(field.default)) for field in fields)
    abi = tuple(_abi_type(field.type) for field in fields)
    public = (record.type.c_name, record.type.cpp_name, tuple((field.c_name, field.cpp_name, _public_type(field.type)) for field in fields))
    return ContractNode(record.type.identity, "variant" if record.type.variant else "record", semantic, abi, public, _references(field.type for field in fields))


def constant_node(identity: tuple[str, ...], constant: NativeField) -> ContractNode:
    semantic = (_semantic_type(constant.type), _value(constant.default))
    public = (constant.c_name, constant.cpp_name, _public_type(constant.type))
    return ContractNode(identity, "constant", semantic, _abi_type(constant.type), public, _references((constant.type,)))


def enum_node(definition: NativeEnum) -> ContractNode:
    semantic = tuple(sorted(((member.logical_name, member.value) for member in definition.members), key=canonical_bytes))
    abi = "uint32_t" if definition.flags else "int32_t"
    public = (definition.type.c_name, definition.type.cpp_name, tuple(sorted(((member.c_name, member.cpp_name) for member in definition.members), key=canonical_bytes)))
    return ContractNode(definition.type.identity, definition.type.nominal, semantic, abi, public, frozenset())


def interface_node(identity: tuple[str, ...], c_name: str, cpp_name: str, operations: Iterable[NativeOperation], kind: str, base: tuple[str, ...] | None = None) -> ContractNode:
    operations = tuple(operation for operation in operations)
    # A base entry is added only for a derived interface, so the digests of interfaces without a base do not change.
    inherited: tuple[CanonicalValue, ...] = () if base is None else (("base", base),)
    semantic = inherited + tuple((operation.logical_name, bool(operation.async_prefix), tuple((_semantic_type(argument.type), argument.type.lifetime) for argument in operation.arguments), _semantic_type(operation.result)) for operation in operations)
    abi = inherited + tuple((bool(operation.async_prefix), tuple(_abi_type(argument.type) for argument in operation.arguments), _abi_type(operation.result)) for operation in operations)
    public = (c_name, cpp_name, *inherited, tuple((operation.c_name, operation.cpp_name, operation.function, operation.async_prefix, tuple(_public_type(argument.type) for argument in operation.arguments), _public_type(operation.result)) for operation in operations))
    types = [operation.result for operation in operations] + [argument.type for operation in operations for argument in operation.arguments]
    references = _references(types) | ({base} if base is not None else set())
    return ContractNode(identity, kind, semantic, abi, public, frozenset(references))


def _semantic_type(native_type: NativeType) -> CanonicalValue:
    if native_type.result_arguments:
        success, error = native_type.result_arguments
        return ("result", _semantic_type(success), _semantic_type(error))

    if native_type.optional_payload is not None:
        return ("optional", _semantic_type(native_type.optional_payload))

    if native_type.stream_element is not None:
        return ("stream", _semantic_type(native_type.stream_element))

    element = native_type.array_element or native_type.list_element

    if element is not None:
        return (native_type.identity[0], _semantic_type(element))

    if native_type.record or native_type.nominal or native_type.interface:
        return ("reference", native_type.identity)

    return ("builtin", native_type.identity[0])


def _abi_type(native_type: NativeType) -> CanonicalValue:
    if native_type.result_arguments:
        success, error = native_type.result_arguments
        return ("result", _abi_type(success), _abi_type(error))

    if native_type.optional_payload is not None:
        return ("optional", _abi_type(native_type.optional_payload))

    if native_type.stream_element is not None:
        return ("stream", _abi_type(native_type.stream_element))

    element = native_type.array_element or native_type.list_element

    if element is not None:
        return (native_type.value_kind, _abi_type(element))

    if native_type.record or native_type.nominal or native_type.interface:
        return ("reference", native_type.identity)

    return (native_type.c_name, native_type.value_kind)


def _public_type(native_type: NativeType) -> CanonicalValue:
    return (native_type.c_name, native_type.cpp_name)


def _references(types: Iterable[NativeType]) -> frozenset[tuple[str, ...]]:
    pending = list(types)
    references = set()

    while pending:
        native_type = pending.pop()
        pending.extend(native_type.result_arguments)
        pending.extend(item for item in (native_type.optional_payload, native_type.array_element, native_type.list_element, native_type.stream_element) if item is not None)

        if native_type.record or native_type.nominal or native_type.interface:
            references.add(native_type.identity)

    return frozenset(references)


def _value(value: SourceValue | None) -> CanonicalValue:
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
        items.append(_value(item))

    return ("collection", value.kind, value.optional, tuple(items))
