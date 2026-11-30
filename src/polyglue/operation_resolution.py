from collections.abc import Mapping
from graphlib import TopologicalSorter
from types import MappingProxyType

from polyglue.interface_body import InterfaceBody
from polyglue.resolved_operation import ResolvedOperation
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_type_key import SourceTypeKey, SpecializationKeys, closed_source_type_key
from polyglue.source_unit import SourceUnit

type OperationKey = tuple[str, bool, tuple[SourceTypeKey, ...]]


# Each interface sees its base operations first, so a redeclaration keeps the declaring operation of its base.
def resolve_interface_operations(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], aliases: SpecializationKeys) -> Mapping[tuple[str, ...], tuple[ResolvedOperation, ...]]:
    own: dict[tuple[str, ...], tuple[ResolvedOperation, ...]] = {}
    bases: dict[tuple[str, ...], tuple[str, ...]] = {}

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body

            if not isinstance(body, InterfaceBody):
                continue

            identity = (*unit.header.name, declaration.name)
            own[identity] = tuple(ResolvedOperation(identity, method.name, method.static, tuple(closed_source_type_key(parameter.type, scope, aliases) for parameter in method.parameters), closed_source_type_key(method.return_type, scope, aliases), method.asynchronous, method.metadata.span) for method in body.methods)

            if body.base is not None:
                bases[identity] = scope.resolve(body.base.name, body.base.span)

    resolved: dict[tuple[str, ...], tuple[ResolvedOperation, ...]] = {}

    for identity in TopologicalSorter({name: (bases[name],) if name in bases else () for name in sorted(own)}).static_order():
        operations: dict[OperationKey, ResolvedOperation] = {_key(operation): operation for operation in resolved.get(bases.get(identity, ()), ())}

        for operation in own[identity]:
            inherited = operations.get(_key(operation))

            if inherited is None:
                operations[_key(operation)] = operation
                continue

            if (inherited.result, inherited.asynchronous) != (operation.result, operation.asynchronous):
                qualified = ".".join((*identity, operation.name))
                raise SemanticError("INHERITED_OPERATION_CONFLICT", f"Redeclared inherited operation has a different contract: {qualified}", operation.span, (inherited.span,))

        resolved[identity] = tuple(operations.values())

    return MappingProxyType(resolved)


def _key(operation: ResolvedOperation) -> OperationKey:
    return (operation.name, operation.static, operation.arguments)
