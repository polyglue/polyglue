import json
import re
from collections.abc import Iterable

from polyglue.annotation import Annotation
from polyglue.annotation_catalog import ANNOTATIONS, APPLE_PLATFORMS
from polyglue.callable_signature import CallableSignature
from polyglue.declaration_kind import DeclarationKind
from polyglue.enum_body import EnumBody
from polyglue.interface_body import InterfaceBody
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_unit import SourceUnit
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.variant_body import VariantBody

PLACEMENTS = {DeclarationKind.RECORD: "record", DeclarationKind.VARIANT: "variant", DeclarationKind.INTERFACE: "interface", DeclarationKind.ENUM: "enum", DeclarationKind.FLAGS: "flags", DeclarationKind.CALLBACK: "callback", DeclarationKind.CONSTANT: "constant", DeclarationKind.SPECIALIZATION: "specialization"}
VERSION = re.compile(r"[0-9]{1,6}(\.[0-9]{1,6}){0,2}")


# Every annotation is checked against the catalog for every target, so an annotation for a target that is not generated still fails when it is unknown or misplaced.
def validate_annotations(units: Iterable[SourceUnit]) -> None:
    for unit in units:
        for declaration in unit.declarations:
            check(declaration.metadata, PLACEMENTS[declaration.kind])
            body = declaration.body

            if isinstance(body, RecordBody):
                for field in body.fields:
                    check(field.metadata, "field")

            if isinstance(body, VariantBody):
                for case in body.cases:
                    check(case.metadata, "variant_case")

            if isinstance(body, EnumBody):
                for member in body.members:
                    check(member.metadata, "enum_member")

            if isinstance(body, InterfaceBody):
                for constant in body.constants:
                    check(constant.metadata, "constant")

            methods = body.methods if isinstance(body, InterfaceBody) else (body,) if isinstance(body, CallableSignature) else ()

            for method in methods:
                if method is not body:
                    check(method.metadata, "method")

                for parameter in method.parameters:
                    check(parameter.metadata, "parameter")


def annotation_string(annotation: Annotation) -> str:
    token = annotation.arguments[0].value.token
    assert token is not None
    return json.loads(token)


def check(metadata: SyntaxMetadata, placement: str) -> None:
    seen: set[tuple[str, ...]] = set()

    for annotation in metadata.annotations:
        name = "@" + ".".join(annotation.name)
        rule = ANNOTATIONS.get(annotation.name)

        if rule is None:
            raise SemanticError("ANNOTATION_UNKNOWN", f"Unknown annotation: {name}", annotation.span)

        if placement not in rule.placements:
            raise SemanticError("ANNOTATION_PLACEMENT", f"{name} is not allowed on a {placement.replace('_', ' ')}", annotation.span)

        if annotation.name in seen:
            raise SemanticError("ANNOTATION_DUPLICATE", f"{name} is repeated", annotation.span)

        seen.add(annotation.name)
        check_arguments(annotation, name, rule.arguments, rule.values)


def check_arguments(annotation: Annotation, name: str, kind: str, values: frozenset[str]) -> None:
    arguments = annotation.arguments

    if kind == "none":
        if arguments:
            raise SemanticError("ANNOTATION_ARGUMENTS", f"{name} takes no arguments", annotation.span)

        return

    if kind == "string":
        if len(arguments) != 1 or arguments[0].name is not None or arguments[0].value.kind != LiteralKind.STRING:
            raise SemanticError("ANNOTATION_ARGUMENTS", f"{name} takes one string argument", annotation.span)

        value = annotation_string(annotation)

        if not value or (values and value not in values):
            expected = ", ".join(f'"{item}"' for item in sorted(values)) if values else "a nonempty string"
            raise SemanticError("ANNOTATION_ARGUMENTS", f"{name} expects {expected}", arguments[0].span)

        return

    keys = [argument.name for argument in arguments]

    if not arguments or None in keys or len(set(keys)) != len(keys) or not set(keys) <= APPLE_PLATFORMS:
        raise SemanticError("ANNOTATION_ARGUMENTS", f"{name} takes distinct named platforms from {', '.join(sorted(APPLE_PLATFORMS))}", annotation.span)

    for argument in arguments:
        token = argument.value.token

        if argument.value.kind != LiteralKind.STRING or token is None or not VERSION.fullmatch(json.loads(token)):
            raise SemanticError("ANNOTATION_ARGUMENTS", f'{name} expects a version string such as "17.0" for {argument.name}', argument.span)
