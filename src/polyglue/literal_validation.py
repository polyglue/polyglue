from collections.abc import Iterable

from polyglue.constant_body import ConstantBody
from polyglue.declaration import Declaration
from polyglue.interface_body import InterfaceBody
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.scalar_literal import DIRECT_KEY_TYPES, SCALAR_TYPES, parse_scalar_literal, require_kind
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.temporal_literal import TEMPORAL_TYPES, parse_temporal_literal
from polyglue.type_expression import TypeExpression


def validate_declaration_literals(declaration: Declaration) -> None:
    body = declaration.body
    if isinstance(body, ConstantBody):
        validate_literal(body.type, body.value)
    elif isinstance(body, InterfaceBody):
        for constant in body.constants:
            validate_literal(constant.body.type, constant.body.value)
    elif isinstance(body, RecordBody):
        for field in body.fields:
            if field.default is not None:
                validate_literal(field.type, field.default)


def validate_literal(expected: TypeExpression, literal: LiteralExpression) -> None:
    # Named types, generic parameters and references require canonical resolution.
    pending = [(expected, literal)]
    while pending:
        expected, literal = pending.pop()
        if not expected.builtin or literal.kind == LiteralKind.REFERENCE:
            continue

        name = expected.name[0]
        kind = literal.kind
        if name == "optional":
            if kind != LiteralKind.NULL:
                pending.append((expected.arguments[0], literal))
            continue

        if kind == LiteralKind.NULL:
            raise SemanticError("INVALID_LITERAL_TYPE", "null requires an optional type", literal.span)

        if name in SCALAR_TYPES:
            parse_scalar_literal(name, literal)
        elif name in TEMPORAL_TYPES:
            parse_temporal_literal(name, literal)
        elif name == "bytes":
            require_kind(literal, name, (LiteralKind.SEQUENCE,))
            for child in literal.children:
                parse_scalar_literal("uint8", child)
        elif name in ("list", "array", "set"):
            require_kind(literal, name, (LiteralKind.SEQUENCE,))
            if name == "set":
                check_unique_keys(expected.arguments[0], literal.children)
            pending.extend((expected.arguments[0], child) for child in reversed(literal.children))
        elif name == "map":
            require_kind(literal, name, (LiteralKind.MAP,))
            key_type, value_type = expected.arguments
            check_unique_keys(key_type, (entry.children[0] for entry in literal.children))
            for entry in reversed(literal.children):
                key, value = entry.children
                pending.append((value_type, value))
                pending.append((key_type, key))
        else:
            raise SemanticError("INVALID_LITERAL_TYPE", f"{name} has no literal form", literal.span)


def check_unique_keys(expected: TypeExpression, literals: Iterable[LiteralExpression]) -> None:
    # References, UUIDs and nominal types need canonical evaluation first.
    if not expected.builtin or expected.name[0] not in DIRECT_KEY_TYPES:
        return

    seen: dict[int | bool | bytes, SourceSpan] = {}
    for literal in literals:
        if literal.kind == LiteralKind.REFERENCE:
            continue
        key = parse_scalar_literal(expected.name[0], literal)
        previous = seen.get(key)
        if previous is not None:
            raise SemanticError("DUPLICATE_COLLECTION_KEY", "Duplicate canonical collection key", literal.span, (previous,))
        seen[key] = literal.span
