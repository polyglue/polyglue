from types import MappingProxyType

from polyglue.constant_body import ConstantBody
from polyglue.declaration import Declaration
from polyglue.integer_literal import parse_integer_token
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.type_expression import TypeExpression


_INTEGER_RANGES = MappingProxyType({
    "int8": (-(1 << 7), (1 << 7) - 1),
    "int16": (-(1 << 15), (1 << 15) - 1),
    "int32": (-(1 << 31), (1 << 31) - 1),
    "int64": (-(1 << 63), (1 << 63) - 1),
    "uint8": (0, (1 << 8) - 1),
    "uint16": (0, (1 << 16) - 1),
    "uint32": (0, (1 << 32) - 1),
    "uint64": (0, (1 << 64) - 1),
})


def validate_declaration_literals(declaration: Declaration) -> None:
    body = declaration.body
    if isinstance(body, ConstantBody):
        _validate_literal(body.type, body.value)
    elif isinstance(body, RecordBody):
        for field in body.fields:
            if field.default is not None:
                _validate_literal(field.type, field.default)


def _validate_literal(expected: TypeExpression, literal: LiteralExpression) -> None:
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

        if name in _INTEGER_RANGES:
            _require_kind(literal, name, (LiteralKind.INTEGER,))
            minimum, maximum = _INTEGER_RANGES[name]
            assert literal.token is not None
            parse_integer_token(literal.token, minimum, maximum, literal.span)
        elif name == "bool":
            _require_kind(literal, name, (LiteralKind.TRUE, LiteralKind.FALSE))
        elif name == "string":
            _require_kind(literal, name, (LiteralKind.STRING,))
        elif name in ("list", "array", "set"):
            _require_kind(literal, name, (LiteralKind.SEQUENCE,))
            pending.extend((expected.arguments[0], child) for child in reversed(literal.children))
        elif name == "map":
            _require_kind(literal, name, (LiteralKind.MAP,))
            key_type, value_type = expected.arguments
            for entry in reversed(literal.children):
                key, value = entry.children
                pending.append((value_type, value))
                pending.append((key_type, key))


def _require_kind(literal: LiteralExpression, name: str, allowed: tuple[LiteralKind, ...]) -> None:
    if literal.kind not in allowed:
        raise SemanticError("INVALID_LITERAL_TYPE", f"Invalid literal for {name}", literal.span)
