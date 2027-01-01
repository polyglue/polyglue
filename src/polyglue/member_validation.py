from collections.abc import Iterable

from polyglue.callable_signature import CallableSignature
from polyglue.declaration import Declaration
from polyglue.declaration_kind import DeclarationKind
from polyglue.enum_body import EnumBody
from polyglue.implementation_languages import IMPLEMENTATION_LANGUAGES
from polyglue.implementation_validation import check_named_implementations
from polyglue.integer_literal import parse_integer_token
from polyglue.interface_body import InterfaceBody
from polyglue.nothrow_validation import check_nothrow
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
        check_names(names)
    elif isinstance(body, EnumBody):
        check_names((member.name, member.metadata.span) for member in body.members)
        check_enum_values(body, declaration.kind == DeclarationKind.FLAGS)
    elif isinstance(body, VariantBody):
        check_names((case.name, case.metadata.span) for case in body.cases)
    elif isinstance(body, InterfaceBody):
        check_implementations(declaration.name, body)
        check_named_implementations(declaration.name, body, declaration.metadata)
        check_nothrow(declaration.name, body, declaration.metadata)
        check_constants(body)

        for method in body.methods:
            check_parameters(method)
    elif isinstance(body, CallableSignature):
        check_parameters(body)


def check_implementations(name: str, body: InterfaceBody) -> None:
    seen: dict[str, SourceSpan] = {}

    for marker in body.implementations:
        if marker.language not in IMPLEMENTATION_LANGUAGES:
            raise SemanticError("UNKNOWN_IMPLEMENTATION", f"Unknown implementation language +{marker.language}. Use one of {', '.join('+' + language for language in IMPLEMENTATION_LANGUAGES)}", marker.span)

        if marker.language in seen:
            raise SemanticError("DUPLICATE_IMPLEMENTATION", f"Interface {name} repeats +{marker.language}", marker.span, (seen[marker.language],))

        seen[marker.language] = marker.span

    # A static operation runs the C or C++ function the application defines, so the interface must say it is implemented there.
    native = {"c", "cpp"} & set(seen)

    for method in body.methods:
        if method.static and not native:
            raise SemanticError("STATIC_WITHOUT_NATIVE", f"Static operation {name}.{method.name} needs an interface implemented in C or C++. Add +cpp or +c after the interface name", method.metadata.span)


# A constant is read through the name of its interface like a static operation, so the two never share a name.
def check_constants(body: InterfaceBody) -> None:
    check_names((constant.name, constant.span) for constant in body.constants)
    operations = {method.name: method.metadata.span for method in body.methods}

    for constant in body.constants:
        if constant.name in operations:
            raise SemanticError("DUPLICATE_MEMBER", f"Duplicate member name: {constant.name}", constant.span, (operations[constant.name],))


def check_parameters(signature: CallableSignature) -> None:
    check_names((parameter.name, parameter.metadata.span) for parameter in signature.parameters)


def check_names(names: Iterable[tuple[str, SourceSpan]]) -> None:
    seen: dict[str, SourceSpan] = {}

    for name, span in names:
        previous = seen.get(name)
        if previous is not None:
            raise SemanticError("DUPLICATE_MEMBER", f"Duplicate member name: {name}", span, (previous,))

        seen[name] = span


def check_enum_values(body: EnumBody, flags: bool) -> None:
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
