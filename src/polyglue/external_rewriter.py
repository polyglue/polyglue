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
# The containers that hold an element in a form of its own, which decides whether an adapter converts it there.
ELEMENT_HOLDERS = {"array": "element", "list": "element", "set": "element", "map": "element", "WeakRef": "element", "Stream": "stream"}


# Replaces every type one source file writes with the name of an external type, or the alias an import gives it, by the external type's representation, and records the first use of each external type in each position, and as the direct element of a container.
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
            return value if methods is value.methods else replace(value, methods=methods)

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

        if node.builtin and node.name[-1] in ELEMENT_HOLDERS:
            self.element(node.arguments[0], ELEMENT_HOLDERS[node.name[-1]])

        current = replace(node, arguments=arguments) if any(new is not old for new, old in zip(arguments, node.arguments, strict=True)) else node

        identity = self.external(node)

        if identity is None:
            return current

        if node.arguments:
            raise SemanticError("TYPE_ARITY", f"Type {'.'.join(node.name)} expects 0 arguments, found {len(node.arguments)}", node.span)

        self.uses.setdefault((self.scope.header.name, identity, position), node.span)
        representation = self.scope.symbols[identity].body.representation
        return replace(representation, span=node.span, external=identity)

    # The external type a written type names, or None for any other type.
    def external(self, node: TypeExpression) -> tuple[str, ...] | None:
        if node.builtin or node.name[-1] not in self.names:
            return None

        identity = self.scope.resolve(node.name, node.span)
        return identity if isinstance(self.scope.symbols[identity].body, ExternalBody) else None

    # Records the first container that holds an external type directly, so an error about its elements names that container and not another use.
    def element(self, node: TypeExpression, holder: str) -> None:
        identity = self.external(node)

        if identity is not None:
            self.uses.setdefault((self.scope.header.name, identity, holder), node.span)
