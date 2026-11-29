import json
from collections.abc import Iterable
from graphlib import TopologicalSorter
from hashlib import sha256

from polyglue.declaration import Declaration
from polyglue.interface_body import InterfaceBody
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import lower_names
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.type_expression import TypeExpression

_INTEGER_TYPES = {(prefix + str(width),): ("u" if prefix == "uint" else "") + f"int{width}_t" for prefix in ("int", "uint") for width in (8, 16, 32, 64)}
_FLOAT_TYPES = {("float32",): ("float", 32), ("float64",): ("double", 64)}


def lower_native(analysis: SourceAnalysis, source_span: SourceSpan, *, allow_async: bool) -> NativePlan:
    if not analysis.units:
        raise SemanticError("NATIVE_EMPTY", "Select at least one IDL source to generate native bindings", source_span)

    module = analysis.units[0].header.name
    module_c_parts = tuple(lower_names(part, source_span)[0] for part in module)

    if module_c_parts[0] in {"std", "polyglue"}:
        raise SemanticError("NATIVE_NAME", "Module collides with a reserved native namespace", source_span)

    prefix = "pg_" + "_".join(module_c_parts)
    namespace = "::".join(module_c_parts)
    entries = {}

    for unit, scope in zip(analysis.units, analysis.scopes, strict=True):
        if unit.header.name != module:
            raise SemanticError("NATIVE_MODULES", "The native backend currently accepts one logical module", unit.header.span)

        _check_metadata(unit.header.metadata)

        for declaration in unit.declarations:
            entries[(*module, declaration.name)] = (declaration, scope)

    if not entries:
        raise SemanticError("NATIVE_EMPTY", "Select at least one declaration to generate native bindings", source_span)

    types = {}
    c_names: set[str] = set()
    cpp_names: set[str] = set()

    for identity, (declaration, _) in sorted(entries.items()):
        _check_metadata(declaration.metadata)

        if not declaration.public or not isinstance(declaration.body, (RecordBody, InterfaceBody)):
            raise _unsupported("Expected a public record or interface", declaration.span)

        c_name, cpp_name = lower_names(declaration.name, declaration.span, type_name=True)
        _reserve(c_name, c_names, declaration.span)
        _reserve(cpp_name, cpp_names, declaration.span)

        if isinstance(declaration.body, RecordBody):
            types[identity] = NativeType(identity, f"{prefix}_value_{c_name}", cpp_name)

    records = {}

    for identity, (declaration, scope) in sorted(entries.items()):
        body = declaration.body

        if not isinstance(body, RecordBody):
            continue

        if body.parameters or not body.fields:
            raise _unsupported("Expected a nonempty record without generic parameters", declaration.span)

        if any(field.default is not None for field in body.fields):
            raise _unsupported("Native record defaults are not implemented", declaration.span)

        fields = _fields(((field.name, field.type, field.metadata) for field in body.fields), scope, types)
        records[identity] = NativeRecord(types[identity], fields)

    graph = {identity: tuple(field.type.identity for field in record.fields if field.type.record) for identity, record in records.items()}
    ordered = tuple(records[key] for key in TopologicalSorter(graph).static_order())
    fingerprints: dict[tuple[str, ...], str] = {}

    for record in ordered:
        fields = [(field.logical_name, _type_contract(field.type, fingerprints)) for field in record.fields]
        fingerprints[record.type.identity] = _fingerprint((record.type.identity, fields)).hex()

    interfaces = []
    symbols = set()

    for identity, (declaration, scope) in sorted(entries.items()):
        if isinstance(declaration.body, InterfaceBody):
            interface = _lower_interface(declaration, declaration.body, identity, scope, types, prefix, fingerprints, allow_async=allow_async)
            interfaces.append(interface)

            for operation in interface.operations:
                _reserve(operation.function, symbols, declaration.span)

    return NativePlan(module, namespace, prefix.upper() + "_NATIVE", ordered, tuple(interfaces))


def _lower_interface(declaration: Declaration, body: InterfaceBody, identity: tuple[str, ...], scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, fingerprints: dict[tuple[str, ...], str], *, allow_async: bool) -> NativeInterface:

    if body.base is not None:
        raise _unsupported("Native interface inheritance is not implemented", declaration.span)

    c_name, cpp_name = lower_names(declaration.name, declaration.span, type_name=True)
    c_interface = f"{prefix}_interface_{c_name}"
    c_members = {"header"}
    cpp_members = {"bind", "connect", cpp_name}
    operations = []
    methods = []

    for method in body.methods:
        _check_metadata(method.metadata)

        if method.static:
            raise _unsupported("Expected an instance operation", method.metadata.span)

        if method.asynchronous and not allow_async:
            raise _unsupported("Async operations currently require the C or C++ target", method.metadata.span)

        c_method, cpp_method = lower_names(method.name, method.metadata.span)
        _reserve(c_method, c_members, method.metadata.span)
        _reserve(cpp_method, cpp_members, method.metadata.span)
        arguments = _fields(((parameter.name, parameter.type, parameter.metadata) for parameter in method.parameters), scope, types)
        result = _lower_type(method.return_type, scope, types, result=True)
        function = f"{prefix}_call_{c_name}_{c_method}"
        signature = (method.name, [_type_contract(arg.type, fingerprints) for arg in arguments], _type_contract(result, fingerprints))
        async_prefix = ""
        async_contract = None

        if method.asynchronous:
            async_prefix = f"{prefix}_async_{c_name}_{c_method}"
            async_contract = _fingerprint(("polyglue.native.async.1", identity, signature))
            signature = (*signature, async_contract.hex())

        methods.append(signature)
        operations.append(NativeOperation(method.name, c_method, cpp_method, function, arguments, result, async_prefix, async_contract))

    contract = _fingerprint(("polyglue.native.sync.1", identity, methods))
    has_async = any(operation.async_contract is not None for operation in operations)
    return NativeInterface(c_interface, cpp_name, tuple(operations), contract, has_async)


def _fields(fields: Iterable[tuple[str, TypeExpression, SyntaxMetadata]], scope: SourceScope, types: dict[tuple[str, ...], NativeType]) -> tuple[NativeField, ...]:
    lowered = []
    c_names: set[str] = set()
    cpp_names: set[str] = set()

    for name, node, metadata in fields:
        _check_metadata(metadata)
        c_name, cpp_name = lower_names(name, node.span)
        _reserve(c_name, c_names, node.span)
        _reserve(cpp_name, cpp_names, node.span)
        lowered.append(NativeField(name, c_name, cpp_name, _lower_type(node, scope, types)))

    return tuple(lowered)


def _lower_type(node: TypeExpression, scope: SourceScope, types: dict[tuple[str, ...], NativeType], *, result: bool = False) -> NativeType:
    if node.builtin:
        if node.name == ("bool",):
            return NativeType(node.name, "uint8_t", "bool", boolean=True)

        if node.name in _FLOAT_TYPES:
            name, width = _FLOAT_TYPES[node.name]
            return NativeType(node.name, name, name, float_width=width)

        c_name = _INTEGER_TYPES.get(node.name)

        if c_name is not None:
            return NativeType(node.name, c_name, c_name)

        if result and node.name == ("void",):
            return NativeType(node.name, "void", "void")
    else:
        identity = scope.resolve(node.name, node.span)

        if identity in types:
            return types[identity]

    raise _unsupported(f"Native type is not implemented: {'.'.join(node.name)}", node.span)


def _reserve(name: str, used: set[str], span: SourceSpan) -> None:
    if name in used:
        raise SemanticError("NATIVE_NAME_COLLISION", f"Native identifier collision: {name}", span)

    used.add(name)


def _check_metadata(metadata: SyntaxMetadata) -> None:
    if metadata.annotations:
        raise _unsupported("Native annotations are not implemented", metadata.span)


def _type_contract(native_type: NativeType, fingerprints: dict[tuple[str, ...], str]) -> tuple[tuple[str, ...], str]:
    return native_type.identity, fingerprints.get(native_type.identity, "")


def _fingerprint(contract: tuple) -> bytes:
    return sha256(json.dumps(contract, separators=(",", ":"), ensure_ascii=True).encode("ascii")).digest()


def _unsupported(message: str, span: SourceSpan) -> SemanticError:
    return SemanticError("NATIVE_UNSUPPORTED", message, span)
