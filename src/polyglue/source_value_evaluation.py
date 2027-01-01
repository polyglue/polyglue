from collections.abc import Mapping
from dataclasses import replace
from graphlib import TopologicalSorter
from types import MappingProxyType

from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.constant_body import ConstantBody
from polyglue.declaration import Declaration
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
from polyglue.source_type_key import SpecializationKeys, source_type_key
from polyglue.source_unit import SourceUnit
from polyglue.temporal_literal import TEMPORAL_TYPES, parse_temporal_literal
from polyglue.type_expression import TypeExpression
from polyglue.value_bodies import value_bodies
from polyglue.value_reference import ValueReference

ValueType = tuple[tuple[str, ...], bool]
COLLECTION_TYPES = {("list",), ("array",), ("set",), ("map",)}


def evaluate_source_values(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], references: Mapping[SourceSpan, ValueReference], aliases: SpecializationKeys) -> tuple[Mapping[SourceSpan, ScalarValue], Mapping[SourceSpan, CollectionValue]]:
    roots: dict[SourceSpan, tuple[ValueType, LiteralExpression]] = {}
    constants: dict[tuple[str, ...], SourceSpan] = {}
    members: dict[ValueReference, int] = {}
    key_groups: list[tuple[SourceSpan, ...]] = []

    for unit, scope in zip(units, scopes, strict=True):
        for identity, declaration in value_bodies(unit):
            body = declaration.body
            if isinstance(body, ConstantBody):
                constants[identity] = body.value.span
                collect_values(body.type, body.value, scope, frozenset(), roots, key_groups, closed=True)
            elif isinstance(body, RecordBody):
                parameters = frozenset((parameter.name,) for parameter in body.parameters)
                for field in body.fields:
                    if field.default is not None:
                        closed = not parameters or source_type_key(field.type, scope, parameters, aliases) is not None
                        collect_values(field.type, field.default, scope, parameters, roots, key_groups, closed=closed)
            elif isinstance(declaration, Declaration) and isinstance(body, EnumBody):
                minimum, maximum = (0, (1 << 32) - 1) if declaration.kind == DeclarationKind.FLAGS else (-(1 << 31), (1 << 31) - 1)
                for member in body.members:
                    members[ValueReference(identity, member.name)] = parse_integer_token(member.integer_token, minimum, maximum, member.metadata.span)

    graph = {span: dependencies(value_type[0], literal, references.get(span), constants) for span, (value_type, literal) in roots.items()}
    values: dict[SourceSpan, SourceValue] = {}

    for span in TopologicalSorter(graph).static_order():
        if span not in roots:
            continue

        value_type, literal = roots[span]
        value = evaluate(value_type, literal, references.get(span), constants, members, values)

        if value is not None:
            values[span] = value

    scalars = {span: value for span, value in values.items() if isinstance(value, ScalarValue)}
    collections = {span: value for span, value in values.items() if isinstance(value, CollectionValue)}

    for group in key_groups:
        check_unique_keys(group, scalars)

    return MappingProxyType(scalars), MappingProxyType(collections)


def resolve_value_type(expected: TypeExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]], *, closed: bool) -> ValueType | None:
    optional = expected.builtin and expected.name == ("optional",)
    node = expected.arguments[0] if optional else expected
    if node.builtin:
        return (node.name, optional) if node.name[0] in SCALAR_TYPES or node.name[0] in TEMPORAL_TYPES or node.name == ("bytes",) or (closed and node.name in COLLECTION_TYPES) else None
    if node.name in parameters:
        return None
    identity = scope.resolve(node.name, node.span)
    if scope.symbols[identity].kind in (DeclarationKind.ENUM, DeclarationKind.FLAGS):
        return identity, optional
    return None


def evaluate(value_type: ValueType, literal: LiteralExpression, reference: ValueReference | None, constants: Mapping[tuple[str, ...], SourceSpan], members: Mapping[ValueReference, int], values: Mapping[SourceSpan, SourceValue]) -> SourceValue | None:
    identity, optional = value_type
    if reference is not None:
        if reference.member is not None:
            return ScalarValue(identity, optional, members[reference])

        target = values.get(constants[reference.declaration])
        return replace(target, optional=optional) if target is not None else None

    if identity in COLLECTION_TYPES:
        return materialize_collection(identity[0], optional, literal, values)

    if optional and literal.kind == LiteralKind.NULL:
        return ScalarValue(identity, optional, None)

    # A bytes literal is a sequence of uint8 values.
    if identity == ("bytes",):
        return ScalarValue(identity, optional, bytes(parse_scalar_literal("uint8", child) for child in literal.children))

    if len(identity) == 1 and identity[0] in TEMPORAL_TYPES:
        return ScalarValue(identity, optional, parse_temporal_literal(identity[0], literal))

    if len(identity) == 1:
        return ScalarValue(identity, optional, parse_scalar_literal(identity[0], literal))

    raise SemanticError("INVALID_LITERAL_TYPE", "Enum and flags literals require a declared member reference", literal.span)


def dependencies(identity: tuple[str, ...], literal: LiteralExpression, reference: ValueReference | None, constants: Mapping[tuple[str, ...], SourceSpan]) -> tuple[SourceSpan, ...]:
    if reference is not None:
        return () if reference.member is not None else (constants[reference.declaration],)

    if identity == ("map",):
        return tuple(item.span for entry in literal.children for item in entry.children)

    return tuple(item.span for item in literal.children)


def materialize_collection(kind: str, optional: bool, literal: LiteralExpression, values: Mapping[SourceSpan, SourceValue]) -> CollectionValue | None:
    if literal.kind == LiteralKind.NULL:
        return CollectionValue(kind, optional, None)

    if kind == "map":
        if any(item.span not in values for entry in literal.children for item in entry.children):
            return None

        entries = tuple((values[key.span], values[value.span]) for key, value in (entry.children for entry in literal.children))
        return CollectionValue(kind, optional, entries)

    if any(item.span not in values for item in literal.children):
        return None

    return CollectionValue(kind, optional, tuple(values[item.span] for item in literal.children))


def collect_values(expected: TypeExpression, literal: LiteralExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]], roots: dict[SourceSpan, tuple[ValueType, LiteralExpression]], key_groups: list[tuple[SourceSpan, ...]], *, closed: bool) -> None:
    pending = [(expected, literal)]
    while pending:
        expected, literal = pending.pop()
        value_type = resolve_value_type(expected, scope, parameters, closed=closed)
        if value_type is not None and literal.span not in roots:
            roots[literal.span] = (value_type, literal)

        if value_type is not None and value_type[0] not in COLLECTION_TYPES:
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
        else:
            # Validation already rejected literals of every other type.
            key_type, value_type = expected.arguments
            key_groups.append(tuple(entry.children[0].span for entry in literal.children))
            for entry in reversed(literal.children):
                key, value = entry.children
                pending.append((value_type, value))
                pending.append((key_type, key))


def check_unique_keys(spans: tuple[SourceSpan, ...], values: Mapping[SourceSpan, ScalarValue]) -> None:
    seen: dict[int | bool | bytes | None, SourceSpan] = {}
    for span in spans:
        value = values.get(span)
        if value is None:
            continue
        previous = seen.get(value.payload)
        if previous is not None:
            raise SemanticError("DUPLICATE_COLLECTION_KEY", "Duplicate canonical collection key", span, (previous,))
        seen[value.payload] = span
