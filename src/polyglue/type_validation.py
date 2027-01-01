from collections.abc import Mapping
from types import MappingProxyType

from polyglue.callable_signature import CallableSignature
from polyglue.constant_body import ConstantBody
from polyglue.declaration import Declaration
from polyglue.declaration_kind import DeclarationKind
from polyglue.interface_body import InterfaceBody
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.specialization_body import SpecializationBody
from polyglue.type_expression import TypeExpression
from polyglue.type_position import TypePosition
from polyglue.variant_body import VariantBody

BUILTIN_ARITIES = MappingProxyType(
    {
        "bool": 0,
        "int8": 0,
        "int16": 0,
        "int32": 0,
        "int64": 0,
        "uint8": 0,
        "uint16": 0,
        "uint32": 0,
        "uint64": 0,
        "float32": 0,
        "float64": 0,
        "string": 0,
        "bytes": 0,
        "void": 0,
        "date": 0,
        "time": 0,
        "timestamp": 0,
        "duration": 0,
        "uuid": 0,
        "DataView": 0,
        "MutableDataView": 0,
        "DataRef": 0,
        "list": 1,
        "array": 1,
        "set": 1,
        "map": 2,
        "optional": 1,
        "Result": 2,
        "Stream": 1,
        "WeakRef": 1,
    }
)


def validate_declaration_types(declaration: Declaration, scope: SourceScope, static_interfaces: frozenset[tuple[str, ...]]) -> None:
    body = declaration.body
    public = declaration.public
    parameters: dict[tuple[str, ...], SourceSpan] = {}
    expressions: list[tuple[TypeExpression, TypePosition]] = []

    if isinstance(body, RecordBody):
        for parameter in body.parameters:
            name = (parameter.name,)
            previous = parameters.get(name)
            binding = scope.bindings.get(parameter.name)
            local = scope.symbols.get((*scope.header.name, parameter.name))

            if previous is not None:
                raise SemanticError("GENERIC_PARAMETER_CONFLICT", f"Duplicate generic parameter: {parameter.name}", parameter.span, (previous,))

            if binding is not None:
                raise SemanticError("GENERIC_PARAMETER_CONFLICT", f"Generic parameter conflicts with an import: {parameter.name}", parameter.span, (binding.span,))

            if local is not None:
                raise SemanticError("GENERIC_PARAMETER_CONFLICT", f"Generic parameter conflicts with a declaration: {parameter.name}", parameter.span, (local.span,))

            parameters[name] = parameter.span

        expressions.extend((field.type, TypePosition.VALUE) for field in body.fields)
    elif isinstance(body, VariantBody):
        expressions.extend((case.payload, TypePosition.VALUE) for case in body.cases if case.payload is not None)
    elif isinstance(body, InterfaceBody):
        for method in body.methods:
            expressions.extend(callable_types(method))

        expressions.extend((constant.body.type, TypePosition.VALUE) for constant in body.constants)
    elif isinstance(body, CallableSignature):
        expressions.extend(callable_types(body))
    elif isinstance(body, ConstantBody):
        expressions.append((body.type, TypePosition.VALUE))
    elif isinstance(body, SpecializationBody):
        expressions.append((body.target, TypePosition.VALUE))

    for expression, position in expressions:
        check_types(expression, scope, parameters, public, static_interfaces, position)


def callable_types(signature: CallableSignature) -> list[tuple[TypeExpression, TypePosition]]:
    position = TypePosition.VALUE if signature.asynchronous else TypePosition.SYNC_PARAMETER
    return [(parameter.type, position) for parameter in signature.parameters] + [(signature.return_type, TypePosition.RETURN)]


def check_types(expression: TypeExpression, scope: SourceScope, parameters: Mapping[tuple[str, ...], SourceSpan], public: bool, static_interfaces: frozenset[tuple[str, ...]], position: TypePosition) -> None:
    pending = [(expression, position)]

    while pending:
        node, position = pending.pop()
        if node.builtin:
            arity = BUILTIN_ARITIES[node.name[0]]
        elif node.name in parameters:
            arity = 0
        else:
            identity = scope.resolve(node.name, node.span)
            target = scope.symbols[identity]

            if target.kind == DeclarationKind.CONSTANT:
                raise SemanticError("INVALID_TYPE_REFERENCE", f"Constant is not a type: {'.'.join(identity)}", node.span, (target.span,))

            if public and not target.public:
                raise SemanticError("PRIVATE_SIGNATURE_TYPE", f"Public declaration exposes private type: {'.'.join(identity)}", node.span, (target.span,))

            if identity in static_interfaces:
                raise SemanticError("INVALID_STATIC_VALUE", f"Interface {'.'.join(identity)} has no instance operations, so it cannot be used as a value", node.span, (target.span,))

            arity = len(target.body.parameters) if isinstance(target.body, RecordBody) else 0

        if len(node.arguments) != arity:
            name = ".".join(node.name)
            raise SemanticError("TYPE_ARITY", f"Type {name} expects {arity} arguments, found {len(node.arguments)}", node.span)

        if node.builtin:
            check_builtin_position(node, position)
        elif node.name not in parameters:
            check_nominal_position(target, node, position)

        for index in range(len(node.arguments) - 1, -1, -1):
            pending.append((node.arguments[index], argument_position(node, index)))


ARRAY_ELEMENTS = frozenset({"bool", "int8", "int16", "int32", "int64", "uint8", "uint16", "uint32", "uint64", "float32", "float64"})
KEY_TYPES = (ARRAY_ELEMENTS - {"float32", "float64"}) | {"string", "uuid"}


def argument_position(node: TypeExpression, index: int) -> TypePosition:
    if not node.builtin:
        return TypePosition.GENERIC_ARGUMENT

    name = node.name[0]
    if name == "Result" and index == 0:
        return TypePosition.RESULT_SUCCESS
    if name == "optional":
        return TypePosition.OPTIONAL_PAYLOAD
    if name == "array":
        return TypePosition.ARRAY_ELEMENT
    if name in ("map", "set") and index == 0:
        return TypePosition.KEY
    if name == "WeakRef":
        return TypePosition.WEAK_TARGET

    return TypePosition.VALUE


def check_builtin_position(node: TypeExpression, position: TypePosition) -> None:
    name = node.name[0]
    if name == "void" and position not in (TypePosition.RETURN, TypePosition.RESULT_SUCCESS, TypePosition.GENERIC_ARGUMENT):
        raise SemanticError("INVALID_VALUE_POSITION", "void is only valid as a return type or Result success", node.span)
    if name in ("DataView", "MutableDataView") and position not in (TypePosition.SYNC_PARAMETER, TypePosition.GENERIC_ARGUMENT):
        raise SemanticError("INVALID_VALUE_POSITION", f"{name} requires a direct synchronous parameter", node.span)
    if name == "Stream" and position not in (TypePosition.RETURN, TypePosition.GENERIC_ARGUMENT):
        raise SemanticError("INVALID_VALUE_POSITION", "Stream requires a direct return position", node.span)
    if name == "optional" and position == TypePosition.OPTIONAL_PAYLOAD:
        raise SemanticError("INVALID_VALUE_POSITION", "Directly nested optional types are invalid", node.span)
    if position == TypePosition.ARRAY_ELEMENT and name not in ARRAY_ELEMENTS:
        raise SemanticError("INVALID_ARRAY_ELEMENT", "array requires a fixed-width numeric or bool element", node.span)
    if position == TypePosition.KEY and name not in KEY_TYPES:
        raise SemanticError("INVALID_KEY_TYPE", "Collection key is not a portable key type", node.span)
    if position == TypePosition.WEAK_TARGET:
        raise SemanticError("INVALID_WEAK_TARGET", "WeakRef requires a concrete interface type", node.span)


def check_nominal_position(target: Declaration, node: TypeExpression, position: TypePosition) -> None:
    # Specializations and generic parameters require concrete expansion before final validation.
    if target.kind == DeclarationKind.SPECIALIZATION:
        return
    if position == TypePosition.ARRAY_ELEMENT:
        raise SemanticError("INVALID_ARRAY_ELEMENT", "array requires a fixed-width numeric or bool element", node.span, (target.span,))
    if position == TypePosition.KEY and target.kind != DeclarationKind.ENUM:
        raise SemanticError("INVALID_KEY_TYPE", "Collection key is not a portable key type", node.span, (target.span,))
    if position == TypePosition.WEAK_TARGET and target.kind != DeclarationKind.INTERFACE:
        raise SemanticError("INVALID_WEAK_TARGET", "WeakRef requires a concrete interface type", node.span, (target.span,))
