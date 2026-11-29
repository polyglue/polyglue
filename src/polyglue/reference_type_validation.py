from collections.abc import Mapping

from polyglue.constant_body import ConstantBody
from polyglue.declaration_kind import DeclarationKind
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.type_expression import TypeExpression
from polyglue.value_reference import ValueReference


# A preorder sequence with arities preserves tree structure without recursive
# hashing or comparison. Builtins have one segment, nominal IDs have at least two.
_TypeKey = tuple[tuple[tuple[str, ...], int], ...]


def validate_reference_types(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], references: Mapping[SourceSpan, ValueReference]) -> None:
    constant_types: dict[tuple[str, ...], _TypeKey | None] = {}
    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            if isinstance(declaration.body, ConstantBody):
                constant_types[(*unit.header.name, declaration.name)] = _type_key(declaration.body.type, scope, frozenset())

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body
            if isinstance(body, ConstantBody):
                _validate_expression(body.type, body.value, scope, frozenset(), references, constant_types)
            elif isinstance(body, RecordBody):
                parameters = frozenset((parameter.name,) for parameter in body.parameters)
                for field in body.fields:
                    if field.default is not None:
                        _validate_expression(field.type, field.default, scope, parameters, references, constant_types)


def _type_key(expression: TypeExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]]) -> _TypeKey | None:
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


def _validate_expression(expected: TypeExpression, literal: LiteralExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]], references: Mapping[SourceSpan, ValueReference], constant_types: Mapping[tuple[str, ...], _TypeKey | None]) -> None:
    pending = [(expected, literal)]
    while pending:
        expected, literal = pending.pop()
        if literal.kind == LiteralKind.REFERENCE:
            reference = references[literal.span]
            actual = constant_types[reference.declaration] if reference.member is None else ((reference.declaration, 0),)
            required = _type_key(expected, scope, parameters)
            if actual is None or required is None:
                continue
            if actual == required:
                continue
            # An optional may be initialized with an exact payload value, but
            # a reference of optional type cannot implicitly lose its presence tag.
            if required[0] == (("optional",), 1) and actual == required[1:]:
                continue
            target = scope.symbols[reference.declaration]
            raise SemanticError("REFERENCE_TYPE_MISMATCH", "Referenced value has an incompatible declared type", literal.span, (expected.span, target.span))
        if not expected.builtin:
            continue
        name = expected.name[0]
        if name == "optional":
            if literal.kind != LiteralKind.NULL:
                pending.append((expected.arguments[0], literal))
        elif name in ("list", "array", "set"):
            pending.extend((expected.arguments[0], child) for child in reversed(literal.children))
        elif name == "map":
            for entry in reversed(literal.children):
                key, value = entry.children
                pending.append((expected.arguments[1], value))
                pending.append((expected.arguments[0], key))
