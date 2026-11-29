from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.type_expression import TypeExpression
from polyglue.variant_body import VariantBody


_Identity = tuple[str, ...]
_Edge = tuple[_Identity, SourceSpan]


def validate_value_layouts(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...]) -> None:
    graph: dict[_Identity, list[_Edge]] = {}

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body
            if isinstance(body, RecordBody) and not body.parameters:
                expressions = [field.type for field in body.fields]
            elif isinstance(body, VariantBody):
                expressions = [case.payload for case in body.cases if case.payload is not None]
            else:
                continue

            identity = (*unit.header.name, declaration.name)
            graph[identity] = _layout_edges(expressions, scope)

    _check_cycles(graph)


def _layout_edges(expressions: list[TypeExpression], scope: SourceScope) -> list[_Edge]:
    edges: list[_Edge] = []
    pending = list(reversed(expressions))

    while pending:
        node = pending.pop()
        if node.builtin:
            # Tagged payloads are inline, while collections and capabilities provide indirection.
            if node.name[0] in ("optional", "Result"):
                pending.extend(reversed(node.arguments))
            continue

        identity = scope.resolve(node.name, node.span)
        body = scope.symbols[identity].body
        # Generic records and explicit aliases need concrete substitution before layout validation.
        if isinstance(body, VariantBody) or (isinstance(body, RecordBody) and not body.parameters):
            edges.append((identity, node.span))

    return edges


def _check_cycles(graph: dict[_Identity, list[_Edge]]) -> None:
    completed: set[_Identity] = set()

    for root in sorted(graph):
        if root in completed:
            continue

        active = {root: 0}
        stack = [(root, iter(graph[root]))]
        incoming: list[SourceSpan] = []

        while stack:
            owner, edges = stack[-1]
            edge = next(edges, None)
            if edge is None:
                stack.pop()
                del active[owner]
                completed.add(owner)
                if stack:
                    incoming.pop()
                continue

            target, span = edge
            if target in completed:
                continue
            if target in active:
                start = active[target]
                chain = [identity for identity, _ in stack[start:]] + [target]
                path = " -> ".join(".".join(identity) for identity in chain)
                raise SemanticError("RECURSIVE_VALUE_LAYOUT", f"Recursive by-value layout: {path}", span, tuple(incoming[start:]))

            active[target] = len(stack)
            stack.append((target, iter(graph[target])))
            incoming.append(span)
