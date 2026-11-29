from collections.abc import Mapping
from types import MappingProxyType

from polyglue.constant_body import ConstantBody
from polyglue.declaration_kind import DeclarationKind
from polyglue.enum_body import EnumBody
from polyglue.integer_literal import parse_integer_token
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.scalar_literal import SCALAR_TYPES, parse_scalar_literal
from polyglue.scalar_value import ScalarValue
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.type_expression import TypeExpression
from polyglue.value_reference import ValueReference


_ScalarType = tuple[tuple[str, ...], bool]


def evaluate_scalar_values(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], references: Mapping[SourceSpan, ValueReference]) -> Mapping[SourceSpan, ScalarValue]:
    roots: dict[SourceSpan, tuple[_ScalarType, LiteralExpression]] = {}
    constants: dict[tuple[str, ...], SourceSpan] = {}
    members: dict[ValueReference, int] = {}
    key_groups: list[tuple[SourceSpan, ...]] = []

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body
            identity = (*unit.header.name, declaration.name)
            if isinstance(body, ConstantBody):
                constants[identity] = body.value.span
                _collect_scalars(body.type, body.value, scope, frozenset(), roots, key_groups)
            elif isinstance(body, RecordBody):
                parameters = frozenset((parameter.name,) for parameter in body.parameters)
                for field in body.fields:
                    if field.default is not None:
                        _collect_scalars(field.type, field.default, scope, parameters, roots, key_groups)
            elif isinstance(body, EnumBody):
                minimum, maximum = (0, (1 << 32) - 1) if declaration.kind == DeclarationKind.FLAGS else (-(1 << 31), (1 << 31) - 1)
                for member in body.members:
                    members[ValueReference(identity, member.name)] = parse_integer_token(member.integer_token, minimum, maximum, member.metadata.span)

    values: dict[SourceSpan, ScalarValue | None] = {}
    # Reference cycles and type compatibility have already been checked. Walk
    # each unresolved scalar chain once and reuse immutable payloads on unwind.
    for root in roots:
        pending = [root]
        while pending:
            span = pending[-1]
            if span in values:
                pending.pop()
                continue
            scalar_type, literal = roots[span]
            reference = references.get(span)
            if reference is not None and reference.member is None:
                target = constants[reference.declaration]
                if target in roots and target not in values:
                    pending.append(target)
                    continue
            values[span] = _evaluate(scalar_type, literal, references, constants, members, values)
            pending.pop()

    for group in key_groups:
        _check_unique_keys(group, values)

    return MappingProxyType({span: value for span, value in values.items() if value is not None})


def _scalar_type(expected: TypeExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]]) -> _ScalarType | None:
    optional = expected.builtin and expected.name == ("optional",)
    node = expected.arguments[0] if optional else expected
    if node.builtin:
        return (node.name, optional) if node.name[0] in SCALAR_TYPES else None
    if node.name in parameters:
        return None
    identity = scope.resolve(node.name, node.span)
    if scope.symbols[identity].kind in (DeclarationKind.ENUM, DeclarationKind.FLAGS):
        return identity, optional
    return None


def _evaluate(scalar_type: _ScalarType, literal: LiteralExpression, references: Mapping[SourceSpan, ValueReference], constants: Mapping[tuple[str, ...], SourceSpan], members: Mapping[ValueReference, int], values: Mapping[SourceSpan, ScalarValue | None]) -> ScalarValue | None:
    identity, optional = scalar_type
    reference = references.get(literal.span)
    if reference is not None:
        if reference.member is not None:
            payload = members[reference]
        else:
            value = values.get(constants[reference.declaration])
            if value is None:
                # Specialization/external/compound evaluation is not implemented yet.
                return None
            payload = value.payload
    elif optional and literal.kind == LiteralKind.NULL:
        payload = None
    elif len(identity) == 1:
        payload = parse_scalar_literal(identity[0], literal)
    else:
        raise SemanticError("INVALID_LITERAL_TYPE", "Enum and flags literals require a declared member reference", literal.span)

    return ScalarValue(identity, optional, payload)


def _collect_scalars(expected: TypeExpression, literal: LiteralExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]], roots: dict[SourceSpan, tuple[_ScalarType, LiteralExpression]], key_groups: list[tuple[SourceSpan, ...]]) -> None:
    pending = [(expected, literal)]
    while pending:
        expected, literal = pending.pop()
        scalar_type = _scalar_type(expected, scope, parameters)
        if scalar_type is not None:
            roots[literal.span] = (scalar_type, literal)
            continue
        if not expected.builtin or literal.kind == LiteralKind.REFERENCE:
            continue
        name = expected.name[0]
        if name == "optional":
            if literal.kind != LiteralKind.NULL:
                pending.append((expected.arguments[0], literal))
        elif name in ("list", "array", "set"):
            if name == "set":
                key_groups.append(tuple(child.span for child in literal.children))
            pending.extend((expected.arguments[0], child) for child in reversed(literal.children))
        elif name == "map":
            key_type, value_type = expected.arguments
            key_groups.append(tuple(entry.children[0].span for entry in literal.children))
            for entry in reversed(literal.children):
                key, value = entry.children
                pending.append((value_type, value))
                pending.append((key_type, key))


def _check_unique_keys(spans: tuple[SourceSpan, ...], values: Mapping[SourceSpan, ScalarValue | None]) -> None:
    seen: dict[int | bool | bytes | None, SourceSpan] = {}
    for span in spans:
        value = values.get(span)
        if value is None:
            continue
        previous = seen.get(value.payload)
        if previous is not None:
            raise SemanticError("DUPLICATE_COLLECTION_KEY", "Duplicate canonical collection key", span, (previous,))
        seen[value.payload] = span
