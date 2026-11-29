from polyglue.declaration_kind import DeclarationKind
from polyglue.source_scope import SourceScope
from polyglue.type_expression import TypeExpression


# A preorder sequence with arities preserves tree structure without recursive
# hashing or comparison. Builtins have one segment, nominal IDs have at least two.
SourceTypeKey = tuple[tuple[tuple[str, ...], int], ...]


def source_type_key(expression: TypeExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]]) -> SourceTypeKey | None:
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
            if scope.symbols[identity].kind == DeclarationKind.SPECIALIZATION:
                # Explicit aliases need the canonical specialization expansion.
                return None
        result.append((identity, len(node.arguments)))
        pending.extend(reversed(node.arguments))
    return tuple(result)
