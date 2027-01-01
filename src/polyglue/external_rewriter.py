from dataclasses import dataclass, field, fields, is_dataclass, replace

from polyglue.declaration import Declaration
from polyglue.declaration_kind import DeclarationKind
from polyglue.external_body import ExternalBody
from polyglue.interface_body import InterfaceBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.type_expression import TypeExpression

# Where a type stands decides how a target converts it: an operation argument or result, a record field or variant payload, a callback signature, a constant, inside a container that an operation or record holds, or as a type argument of a generic record. A type inside a callback, constant or generic record keeps that position.
POSITIONS = {DeclarationKind.CALLBACK: "callback", DeclarationKind.CONSTANT: "constant", DeclarationKind.SPECIALIZATION: "generic"}
# The types whose first argument no adapter converts: the key of a set or map, the target of a weak reference and the element of an array.
KEY_HOLDERS = frozenset({"array", "set", "map", "WeakRef"})


# Replaces every type one source file writes with the name of an external type, or the alias an import gives it, by the external type's representation, and records the first use of each external type in each position, and as an argument no adapter converts.
@dataclass(slots=True)
class ExternalRewriter:
    scope: SourceScope
    names: frozenset[str]
    uses: dict[tuple[tuple[str, ...], tuple[str, ...], str], SourceSpan] = field(default_factory=dict)

    def declaration(self, declaration: Declaration) -> Declaration:
        rewritten = self.rewrite(declaration, POSITIONS.get(declaration.kind, "field"))
        assert isinstance(rewritten, Declaration)
        return rewritten

    # A syntax node is rebuilt only where a type below it changed, so every untouched node stays the same object. An interface base is never replaced, so inheritance validation rejects a base that names an external type.
    def rewrite(self, value: object, position: str) -> object:
        if isinstance(value, TypeExpression):
            return self.type(value, position)

        if isinstance(value, InterfaceBody):
            methods = self.rewrite(value.methods, "operation")
            constants = self.rewrite(value.constants, "constant")
            return value if methods is value.methods and constants is value.constants else replace(value, methods=methods, constants=constants)

        if isinstance(value, tuple):
            items = tuple(self.rewrite(item, position) for item in value)
            return items if any(new is not old for new, old in zip(items, value, strict=True)) else value

        if not is_dataclass(value) or isinstance(value, (SourceSpan, SyntaxMetadata)):
            return value

        changes = {}

        for item in fields(value):
            current = getattr(value, item.name)
            updated = self.rewrite(current, position)

            if updated is not current:
                changes[item.name] = updated

        return replace(value, **changes) if changes else value

    def type(self, node: TypeExpression, position: str) -> TypeExpression:
        inner = ("nested" if node.builtin else "generic") if position in {"operation", "field", "nested"} else position
        arguments = tuple(self.type(argument, inner) for argument in node.arguments)

        if node.builtin and node.arguments and node.name[-1] in KEY_HOLDERS:
            self.key(node.arguments[0])

        current = replace(node, arguments=arguments) if any(new is not old for new, old in zip(arguments, node.arguments, strict=True)) else node

        identity = self.external(node)

        if identity is None:
            return current

        if node.arguments:
            raise SemanticError("TYPE_ARITY", f"Type {'.'.join(node.name)} expects 0 arguments, found {len(node.arguments)}", node.span)

        self.uses.setdefault((self.scope.header.name, identity, position), node.span)
        body = self.scope.symbols[identity].body
        return replace(body.representation, span=node.span, external=identity if body.adapted else ())

    # The external type a written type names, or None for any other type.
    def external(self, node: TypeExpression) -> tuple[str, ...] | None:
        if node.builtin or node.name[-1] not in self.names:
            return None

        identity = self.scope.resolve(node.name, node.span)
        return identity if isinstance(self.scope.symbols[identity].body, ExternalBody) else None

    # Records the first external type that stands where no adapter converts it, so its error names that place and not another use.
    def key(self, node: TypeExpression) -> None:
        identity = self.external(node)

        if identity is not None:
            self.uses.setdefault((self.scope.header.name, identity, "key"), node.span)
