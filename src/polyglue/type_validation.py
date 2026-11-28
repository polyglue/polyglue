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
from polyglue.variant_body import VariantBody


_BUILTIN_ARITIES = MappingProxyType({
    "bool": 0, "int8": 0, "int16": 0, "int32": 0, "int64": 0,
    "uint8": 0, "uint16": 0, "uint32": 0, "uint64": 0, "float32": 0, "float64": 0,
    "string": 0, "bytes": 0, "void": 0, "date": 0, "timestamp": 0, "duration": 0, "uuid": 0,
    "DataView": 0, "MutableDataView": 0, "DataRef": 0, "CancellationToken": 0,
    "list": 1, "array": 1, "set": 1, "map": 2, "optional": 1, "Result": 2, "Stream": 1, "WeakRef": 1,
})


def validate_declaration_types(declaration: Declaration, scope: SourceScope) -> None:
    body = declaration.body
    public = declaration.public
    parameters: dict[tuple[str, ...], SourceSpan] = {}
    expressions = []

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

        expressions.extend(field.type for field in body.fields)
    elif isinstance(body, VariantBody):
        expressions.extend(case.payload for case in body.cases if case.payload is not None)
    elif isinstance(body, InterfaceBody):
        if body.base is not None:
            _check_types(body.base, scope, parameters, public, interface_base=True)

        for method in body.methods:
            expressions.extend(parameter.type for parameter in method.parameters)
            expressions.append(method.return_type)
    elif isinstance(body, CallableSignature):
        expressions.extend(parameter.type for parameter in body.parameters)
        expressions.append(body.return_type)
    elif isinstance(body, ConstantBody):
        expressions.append(body.type)
    elif isinstance(body, SpecializationBody):
        expressions.append(body.target)

    for expression in expressions:
        _check_types(expression, scope, parameters, public)


def _check_types(expression: TypeExpression, scope: SourceScope, parameters: Mapping[tuple[str, ...], SourceSpan], public: bool, *, interface_base: bool = False) -> None:
    pending = [expression]

    while pending:
        node = pending.pop()
        if node.builtin:
            arity = _BUILTIN_ARITIES[node.name[0]]
        elif node.name in parameters:
            arity = 0
        else:
            identity = scope.resolve(node.name, node.span)
            target = scope.symbols[identity]

            if target.kind == DeclarationKind.CONSTANT:
                raise SemanticError("INVALID_TYPE_REFERENCE", f"Constant is not a type: {'.'.join(identity)}", node.span, (target.span,))

            if public and not target.public:
                raise SemanticError("PRIVATE_SIGNATURE_TYPE", f"Public declaration exposes private type: {'.'.join(identity)}", node.span, (target.span,))

            if interface_base and target.kind != DeclarationKind.INTERFACE:
                raise SemanticError("INVALID_BASE_TYPE", "Interface base must be an interface", node.span, (target.span,))

            arity = len(target.body.parameters) if isinstance(target.body, RecordBody) else 0

        if len(node.arguments) != arity:
            name = ".".join(node.name)
            raise SemanticError("TYPE_ARITY", f"Type {name} expects {arity} arguments, found {len(node.arguments)}", node.span)

        pending.extend(reversed(node.arguments))
