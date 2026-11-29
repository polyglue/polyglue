from polyglue.declaration import Declaration
from polyglue.interface_body import InterfaceBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_type_key import SourceTypeKey, source_type_key


def validate_source_overloads(declaration: Declaration, scope: SourceScope) -> None:
    body = declaration.body
    if not isinstance(body, InterfaceBody):
        return

    seen: dict[tuple[str, bool, tuple[SourceTypeKey | None, ...]], SourceSpan] = {}

    for method in body.methods:
        arguments = tuple(source_type_key(parameter.type, scope, frozenset()) for parameter in method.parameters)
        # A later canonical expansion pass must check signatures involving specialization aliases.
        if None in arguments:
            continue

        key = (method.name, method.static, arguments)
        previous = seen.get(key)
        if previous is not None:
            identity = ".".join((*scope.header.name, declaration.name, method.name))
            raise SemanticError("DUPLICATE_OPERATION", f"Duplicate logical operation signature: {identity}", method.metadata.span, (previous,))

        seen[key] = method.metadata.span
