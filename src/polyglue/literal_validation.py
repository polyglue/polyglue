import json
from collections.abc import Iterable
from types import MappingProxyType

from polyglue.constant_body import ConstantBody
from polyglue.declaration import Declaration
from polyglue.float_literal import parse_float_token
from polyglue.integer_literal import parse_integer_token
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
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

_DIRECT_KEYS = frozenset(_INTEGER_RANGES) | {"bool", "string"}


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

        if name in _DIRECT_KEYS:
            _scalar_key(name, literal)
        elif name in ("float32", "float64"):
            _require_kind(literal, name, (LiteralKind.INTEGER, LiteralKind.FLOAT))
            assert literal.token is not None
            parse_float_token(literal.token, int(name[5:]), literal.span)
        elif name in ("list", "array", "set"):
            _require_kind(literal, name, (LiteralKind.SEQUENCE,))
            if name == "set":
                _check_unique_keys(expected.arguments[0], literal.children)
            pending.extend((expected.arguments[0], child) for child in reversed(literal.children))
        elif name == "map":
            _require_kind(literal, name, (LiteralKind.MAP,))
            key_type, value_type = expected.arguments
            _check_unique_keys(key_type, (entry.children[0] for entry in literal.children))
            for entry in reversed(literal.children):
                key, value = entry.children
                pending.append((value_type, value))
                pending.append((key_type, key))


def _require_kind(literal: LiteralExpression, name: str, allowed: tuple[LiteralKind, ...]) -> None:
    if literal.kind not in allowed:
        raise SemanticError("INVALID_LITERAL_TYPE", f"Invalid literal for {name}", literal.span)


def _scalar_key(name: str, literal: LiteralExpression) -> int | bool | bytes:
    if name in _INTEGER_RANGES:
        _require_kind(literal, name, (LiteralKind.INTEGER,))
        minimum, maximum = _INTEGER_RANGES[name]
        assert literal.token is not None
        return parse_integer_token(literal.token, minimum, maximum, literal.span)
    if name == "bool":
        _require_kind(literal, name, (LiteralKind.TRUE, LiteralKind.FALSE))
        return literal.kind == LiteralKind.TRUE
    _require_kind(literal, name, (LiteralKind.STRING,))
    assert literal.token is not None
    return json.loads(literal.token).encode("utf-8")


def _check_unique_keys(expected: TypeExpression, literals: Iterable[LiteralExpression]) -> None:
    # References, UUIDs and nominal types need canonical evaluation first.
    if not expected.builtin or expected.name[0] not in _DIRECT_KEYS:
        return

    seen: dict[int | bool | bytes, SourceSpan] = {}
    for literal in literals:
        if literal.kind == LiteralKind.REFERENCE:
            continue
        key = _scalar_key(expected.name[0], literal)
        previous = seen.get(key)
        if previous is not None:
            raise SemanticError("DUPLICATE_COLLECTION_KEY", "Duplicate canonical collection key", literal.span, (previous,))
        seen[key] = literal.span
