from collections.abc import Mapping
from dataclasses import fields, is_dataclass, replace
from types import MappingProxyType

from polyglue.declaration import Declaration
from polyglue.declaration_kind import DeclarationKind
from polyglue.external_body import ExternalBody
from polyglue.external_type import ExternalType
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.type_expression import TypeExpression

SCALARS = frozenset({"bool", "int8", "int16", "int32", "int64", "uint8", "uint16", "uint32", "uint64", "float32", "float64", "string", "bytes", "date", "timestamp", "duration", "uuid"})
VALUE_KINDS = frozenset({DeclarationKind.RECORD, DeclarationKind.ENUM, DeclarationKind.FLAGS, DeclarationKind.VARIANT})


# Each external type becomes a public symbol of its module, so the IDL and the imports of other modules name it like a declaration.
def bind_external_types(externals: Mapping[tuple[str, ...], ExternalType], symbols: Mapping[tuple[str, ...], Declaration]) -> Mapping[tuple[str, ...], Declaration]:
    if not externals:
        return symbols

    bound = dict(symbols)

    for identity, external in externals.items():
        representation = check_representation(identity, external, symbols)
        metadata = SyntaxMetadata((), (), external.document.span("name"))
        bound[identity] = Declaration(external.name, DeclarationKind.EXTERNAL, True, metadata, ExternalBody(representation))

    return MappingProxyType(bound)


# The canonical representation is a public scalar or declaration of the same module: a value type without type parameters for value semantics and an interface for a resource.
def check_representation(identity: tuple[str, ...], external: ExternalType, symbols: Mapping[tuple[str, ...], Declaration]) -> TypeExpression:
    module = ".".join(identity[:-1])
    span = external.document.span("representation")

    if identity in symbols:
        raise external.document.error("EXTERNAL_TYPE_DUPLICATE", f"External type {external.name} has the name of a declaration of module {module}", "name")

    if external.semantics == "value" and external.representation in SCALARS:
        return TypeExpression((external.representation,), True, (), span)

    prefix, _, local = external.representation.rpartition(".")
    declaration = symbols.get((*identity[:-1], local)) if prefix == module else None
    value = declaration is not None and declaration.kind in VALUE_KINDS and not (isinstance(declaration.body, RecordBody) and declaration.body.parameters)
    resource = declaration is not None and declaration.kind is DeclarationKind.INTERFACE

    if declaration is not None and declaration.public and (value if external.semantics == "value" else resource):
        return TypeExpression((*identity[:-1], local), False, (), span)

    expected = "a scalar or a public record, enum, flags or variant without type parameters" if external.semantics == "value" else "a public interface"
    raise external.document.error("EXTERNAL_TYPE_REPRESENTATION", f"The representation of external type {external.name} must be {expected} of module {module}, written as {module}.Name: {external.representation}", "representation")


# Every type the IDL writes with the name of an external type, or the alias an import gives it, is replaced by its representation, marked with the external type it names. The first use of each external type in each module lets generation report a target that cannot carry it.
def resolve_external_types(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], names: frozenset[str]) -> tuple[tuple[SourceUnit, ...], Mapping[tuple[tuple[str, ...], tuple[str, ...]], SourceSpan]]:
    uses: dict[tuple[tuple[str, ...], tuple[str, ...]], SourceSpan] = {}
    resolved = []

    for unit, scope in zip(units, scopes, strict=True):
        declarations = []

        aliases = {name for name, binding in scope.bindings.items() if not binding.is_module and isinstance(scope.symbols[binding.identity].body, ExternalBody)}
        local = names | aliases

        for declaration in unit.declarations:
            rewritten = rewrite(declaration, scope, local, uses)
            assert isinstance(rewritten, Declaration)
            declarations.append(rewritten)

        resolved.append(replace(unit, declarations=tuple(declarations)))

    return tuple(resolved), MappingProxyType(uses)


# A syntax node is rebuilt only where a type below it changed, so every untouched node stays the same object.
def rewrite(value: object, scope: SourceScope, names: frozenset[str], uses: dict[tuple[tuple[str, ...], tuple[str, ...]], SourceSpan]) -> object:
    if isinstance(value, TypeExpression):
        return rewrite_type(value, scope, names, uses)

    if isinstance(value, tuple):
        items = tuple(rewrite(item, scope, names, uses) for item in value)
        return items if any(new is not old for new, old in zip(items, value, strict=True)) else value

    if not is_dataclass(value) or isinstance(value, (SourceSpan, SyntaxMetadata)):
        return value

    changes = {}

    for item in fields(value):
        current = getattr(value, item.name)
        updated = rewrite(current, scope, names, uses)

        if updated is not current:
            changes[item.name] = updated

    return replace(value, **changes) if changes else value


def rewrite_type(node: TypeExpression, scope: SourceScope, names: frozenset[str], uses: dict[tuple[tuple[str, ...], tuple[str, ...]], SourceSpan]) -> TypeExpression:
    arguments = tuple(rewrite_type(argument, scope, names, uses) for argument in node.arguments)
    current = replace(node, arguments=arguments) if any(new is not old for new, old in zip(arguments, node.arguments, strict=True)) else node

    if node.builtin or node.name[-1] not in names:
        return current

    identity = scope.resolve(node.name, node.span)
    declaration = scope.symbols[identity]

    if not isinstance(declaration.body, ExternalBody):
        return current

    if node.arguments:
        raise SemanticError("TYPE_ARITY", f"Type {'.'.join(node.name)} expects 0 arguments, found {len(node.arguments)}", node.span)

    uses.setdefault((scope.header.name, identity), node.span)
    return replace(declaration.body.representation, span=node.span, external=identity)
