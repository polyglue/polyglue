from polyglue.interface_body import InterfaceBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit


def validate_interface_inheritance(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...]) -> None:
    edges: dict[tuple[str, ...], tuple[tuple[str, ...], SourceSpan]] = {}

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body
            if not isinstance(body, InterfaceBody) or body.base is None:
                continue

            identity = (*unit.header.name, declaration.name)
            base = scope.resolve(body.base.name, body.base.span)
            edges[identity] = (base, body.base.span)

    completed: set[tuple[str, ...]] = set()

    for root in sorted(edges):
        if root in completed:
            continue

        path: list[tuple[str, ...]] = []
        positions: dict[tuple[str, ...], int] = {}
        current = root

        while current in edges and current not in completed:
            if current in positions:
                cycle = path[positions[current]:]
                chain = " -> ".join(".".join(identity) for identity in (*cycle, current))
                spans = tuple(edges[identity][1] for identity in cycle)
                raise SemanticError("INHERITANCE_CYCLE", f"Interface inheritance cycle: {chain}", spans[-1], spans[:-1])

            positions[current] = len(path)
            path.append(current)
            current = edges[current][0]

        completed.update(path)
