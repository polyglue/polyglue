from collections.abc import Iterable

from polyglue.callable_signature import CallableSignature
from polyglue.declaration import Declaration
from polyglue.declaration_kind import DeclarationKind
from polyglue.enum_body import EnumBody
from polyglue.integer_literal import parse_integer_token
from polyglue.interface_body import InterfaceBody
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.variant_body import VariantBody


def validate_declaration_members(declaration: Declaration) -> None:
    body = declaration.body

    if isinstance(body, RecordBody):
        # Type validation has already checked the generic parameter scope.
        names = [(parameter.name, parameter.span) for parameter in body.parameters]
        names.extend((field.name, field.metadata.span) for field in body.fields)
        _check_names(names)
    elif isinstance(body, EnumBody):
        _check_names((member.name, member.metadata.span) for member in body.members)
        _check_enum_values(body, declaration.kind == DeclarationKind.FLAGS)
    elif isinstance(body, VariantBody):
        _check_names((case.name, case.metadata.span) for case in body.cases)
    elif isinstance(body, InterfaceBody):
        for method in body.methods:
            _check_parameters(method)
    elif isinstance(body, CallableSignature):
        _check_parameters(body)


def _check_parameters(signature: CallableSignature) -> None:
    _check_names((parameter.name, parameter.metadata.span) for parameter in signature.parameters)


def _check_names(names: Iterable[tuple[str, SourceSpan]]) -> None:
    seen: dict[str, SourceSpan] = {}

    for name, span in names:
        previous = seen.get(name)
        if previous is not None:
            raise SemanticError("DUPLICATE_MEMBER", f"Duplicate member name: {name}", span, (previous,))

        seen[name] = span


def _check_enum_values(body: EnumBody, flags: bool) -> None:
    minimum, maximum = (0, (1 << 32) - 1) if flags else (-(1 << 31), (1 << 31) - 1)
    values: dict[int, SourceSpan] = {}
    known_bits = 0

    for member in body.members:
        span = member.metadata.span
        value = parse_integer_token(member.integer_token, minimum, maximum, span)
        previous = values.get(value)
        if previous is not None:
            raise SemanticError("DUPLICATE_ENUM_VALUE", f"Duplicate numeric member value: {value}", span, (previous,))

        values[value] = span
        if flags and value != 0 and value & (value - 1) == 0:
            known_bits |= value

    if flags:
        for value, span in values.items():
            if value & ~known_bits:
                raise SemanticError("UNKNOWN_FLAG_BITS", f"Flag value {value} contains undeclared bits", span)
