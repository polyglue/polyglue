import json
from types import MappingProxyType

from polyglue.float_literal import parse_float_token
from polyglue.integer_literal import parse_integer_token
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.semantic_error import SemanticError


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

DIRECT_KEY_TYPES = frozenset(_INTEGER_RANGES) | {"bool", "string"}

SCALAR_TYPES = DIRECT_KEY_TYPES | {"float32", "float64"}


def require_kind(literal: LiteralExpression, name: str, allowed: tuple[LiteralKind, ...]) -> None:
    if literal.kind not in allowed:
        raise SemanticError("INVALID_LITERAL_TYPE", f"Invalid literal for {name}", literal.span)


def parse_scalar_literal(name: str, literal: LiteralExpression) -> int | bool | bytes:
    if name in _INTEGER_RANGES:
        require_kind(literal, name, (LiteralKind.INTEGER,))
        minimum, maximum = _INTEGER_RANGES[name]
        assert literal.token is not None
        return parse_integer_token(literal.token, minimum, maximum, literal.span)
    if name in ("float32", "float64"):
        require_kind(literal, name, (LiteralKind.INTEGER, LiteralKind.FLOAT))
        assert literal.token is not None
        return parse_float_token(literal.token, int(name[5:]), literal.span)
    if name == "bool":
        require_kind(literal, name, (LiteralKind.TRUE, LiteralKind.FALSE))
        return literal.kind == LiteralKind.TRUE
    require_kind(literal, name, (LiteralKind.STRING,))
    assert literal.token is not None
    return json.loads(literal.token).encode("utf-8")

