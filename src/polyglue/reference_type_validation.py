from collections.abc import Mapping

from polyglue.constant_body import ConstantBody
from polyglue.declaration_kind import DeclarationKind
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_type_key import SourceTypeKey, SpecializationKeys, closed_source_type_key, source_type_key
from polyglue.source_unit import SourceUnit
from polyglue.type_expression import TypeExpression
from polyglue.value_bodies import value_bodies
from polyglue.value_reference import ValueReference


def validate_reference_types(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], references: Mapping[SourceSpan, ValueReference], aliases: SpecializationKeys) -> None:
    constant_types: dict[tuple[str, ...], SourceTypeKey] = {}
    declaration_spans: dict[tuple[str, ...], SourceSpan] = {}

    for unit, scope in zip(units, scopes, strict=True):
        for identity, constant in value_bodies(unit):
            declaration_spans[identity] = constant.span

            if isinstance(constant.body, ConstantBody):
                constant_types[identity] = closed_source_type_key(constant.body.type, scope, aliases)

    for unit, scope in zip(units, scopes, strict=True):
        for _, declaration in value_bodies(unit):
            body = declaration.body
            if isinstance(body, ConstantBody):
                validate_expression(body.type, body.value, scope, frozenset(), references, constant_types, declaration_spans, aliases)
            elif isinstance(body, RecordBody):
                parameters = frozenset((parameter.name,) for parameter in body.parameters)
                for field in body.fields:
                    if field.default is not None:
                        validate_expression(field.type, field.default, scope, parameters, references, constant_types, declaration_spans, aliases)


def validate_expression(
    expected: TypeExpression, literal: LiteralExpression, scope: SourceScope, parameters: frozenset[tuple[str, ...]], references: Mapping[SourceSpan, ValueReference], constant_types: Mapping[tuple[str, ...], SourceTypeKey], declaration_spans: Mapping[tuple[str, ...], SourceSpan], aliases: SpecializationKeys
) -> None:
    pending = [(expected, literal)]
    while pending:
        expected, literal = pending.pop()
        if literal.kind == LiteralKind.REFERENCE:
            reference = references[literal.span]
            actual = constant_types[reference.declaration] if reference.member is None else ((reference.declaration, 0),)
            required = source_type_key(expected, scope, parameters, aliases)
            if required is None:
                continue
            if actual == required:
                continue
            # An optional may be initialized with an exact payload value, but
            # a reference of optional type cannot implicitly lose its presence tag.
            if required[0] == (("optional",), 1) and actual == required[1:]:
                continue
            raise SemanticError("REFERENCE_TYPE_MISMATCH", "Referenced value has an incompatible declared type", literal.span, (expected.span, declaration_spans[reference.declaration]))
        if not expected.builtin:
            # Generic parameters take their literals when an instance binds them, and enums and flags take member references.
            if expected.name not in parameters and scope.symbols[scope.resolve(expected.name, expected.span)].kind not in (DeclarationKind.ENUM, DeclarationKind.FLAGS):
                raise SemanticError("INVALID_LITERAL_TYPE", f"{'.'.join(expected.name)} has no literal form", literal.span)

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
