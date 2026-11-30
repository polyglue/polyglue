from collections.abc import Mapping
from graphlib import CycleError, TopologicalSorter
from types import MappingProxyType
from typing import cast

from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.specialization_body import SpecializationBody
from polyglue.type_expression import TypeExpression

# A preorder sequence with arities preserves tree structure without recursive
# hashing or comparison. Builtins have one segment, nominal IDs have at least two.
type SourceTypeKey = tuple[tuple[tuple[str, ...], int], ...]
type SpecializationKeys = Mapping[tuple[str, ...], SourceTypeKey]

_MAX_TYPE_NODES = 8192
_MAX_ALIAS_NODES = 1_000_000


def resolve_specialization_keys(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], *, max_specializations: int = 10_000, max_depth: int = 128) -> SpecializationKeys:
    raw: dict[tuple[str, ...], SourceTypeKey] = {}
    spans = {}

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body

            if isinstance(body, SpecializationBody):
                identity = (*unit.header.name, declaration.name)
                if len(raw) == max_specializations:
                    raise SemanticError("SPECIALIZATION_LIMIT", f"Specialization count exceeds the limit of {max_specializations}", declaration.span)

                raw[identity] = cast(SourceTypeKey, _raw_source_type_key(body.target, scope, frozenset()))
                spans[identity] = declaration.span

    graph = {identity: tuple(node for node, _ in raw[identity] if node in raw) for identity in sorted(raw)}
    resolved: dict[tuple[str, ...], SourceTypeKey] = {}
    paths: dict[tuple[str, ...], tuple[tuple[str, ...], ...]] = {}
    remaining = _MAX_ALIAS_NODES

    try:
        for identity in TopologicalSorter(graph).static_order():
            deepest = max((paths[dependency] for dependency in graph[identity]), key=len, default=())
            paths[identity] = (identity, *deepest)

            if len(paths[identity]) > max_depth:
                chain = " -> ".join(".".join(name) for name in paths[identity])
                raise SemanticError("SPECIALIZATION_LIMIT", f"Specialization expansion exceeds the depth limit of {max_depth}: {chain}", spans[identity])

            key = _expand_specializations(raw[identity], resolved, spans[identity], min(remaining, _MAX_TYPE_NODES))
            resolved[identity] = key
            remaining -= len(key)
    except CycleError as error:
        cycle = tuple(reversed(error.args[1]))
        chain = " -> ".join(".".join(identity) for identity in cycle)
        related = tuple(spans[identity] for identity in cycle[:-2])
        raise SemanticError("SPECIALIZATION_CYCLE", f"Specialization aliases form a cycle: {chain}", spans[cycle[-2]], related) from error

    return MappingProxyType(resolved)


def closed_source_type_key(expression: TypeExpression, scope: SourceScope, aliases: SpecializationKeys) -> SourceTypeKey:
    return cast(SourceTypeKey, source_type_key(expression, scope, frozenset(), aliases))


def source_type_key(expression: TypeExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]], aliases: SpecializationKeys) -> SourceTypeKey | None:
    key = _raw_source_type_key(expression, scope, parameters)

    if key is None:
        return None

    return _expand_specializations(key, aliases, expression.span, _MAX_TYPE_NODES)


def _raw_source_type_key(expression: TypeExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]]) -> SourceTypeKey | None:
    pending = [expression]
    result = []
    while pending:
        node = pending.pop()
        if node.builtin:
            identity = node.name
        elif node.name in parameters:
            # Open types are checked when concrete arguments are substituted.
            return None
        else:
            identity = scope.resolve(node.name, node.span)
        result.append((identity, len(node.arguments)))
        pending.extend(reversed(node.arguments))
    return tuple(result)


def _expand_specializations(key: SourceTypeKey, aliases: SpecializationKeys, span: SourceSpan, limit: int) -> SourceTypeKey:
    expanded = []

    for node in key:
        replacement = aliases.get(node[0], (node,))

        if len(expanded) + len(replacement) > limit:
            raise SemanticError("SPECIALIZATION_LIMIT", "Resolved type exceeds the specialization expansion budget", span)

        expanded.extend(replacement)

    return tuple(expanded)
