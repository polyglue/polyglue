from polyglue.interface_body import InterfaceBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit


def validate_interface_inheritance(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...]) -> frozenset[tuple[str, ...]]:
    edges: dict[tuple[str, ...], tuple[tuple[str, ...], SourceSpan]] = {}
    static_interfaces: dict[tuple[str, ...], SourceSpan] = {}

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body
            if not isinstance(body, InterfaceBody):
                continue

            identity = (*unit.header.name, declaration.name)

            if body.base is None:
                if not body.methods and not body.constants:
                    raise SemanticError("EMPTY_INTERFACE", f"Interface {'.'.join(identity)} has no operations and no constants", declaration.span)

                if all(method.static for method in body.methods):
                    static_interfaces[identity] = declaration.span

                continue

            base = scope.resolve(body.base.name, body.base.span)
            target = scope.symbols[base]

            if not isinstance(target.body, InterfaceBody):
                raise SemanticError("INVALID_BASE_TYPE", "Interface base must be an interface", body.base.span, (target.span,))

            if declaration.public and not target.public:
                raise SemanticError("PRIVATE_SIGNATURE_TYPE", f"Public declaration exposes private type: {'.'.join(base)}", body.base.span, (target.span,))

            edges[identity] = (base, body.base.span)

    completed: set[tuple[str, ...]] = set()

    for root in sorted(edges):
        base, base_span = edges[root]

        static_span = static_interfaces.get(base)

        if static_span is not None:
            raise SemanticError("INVALID_STATIC_BASE", f"Interface {'.'.join(base)} has no instance operations, so it cannot be a base", base_span, (static_span,))

        if root in completed:
            continue

        path: list[tuple[str, ...]] = []
        positions: dict[tuple[str, ...], int] = {}
        current = root

        while current in edges and current not in completed:
            if current in positions:
                cycle = path[positions[current] :]
                chain = " -> ".join(".".join(identity) for identity in (*cycle, current))
                spans = tuple(edges[identity][1] for identity in cycle)
                raise SemanticError("INHERITANCE_CYCLE", f"Interface inheritance cycle: {chain}", spans[-1], spans[:-1])

            positions[current] = len(path)
            path.append(current)
            current = edges[current][0]

        completed.update(path)

    return frozenset(static_interfaces)
