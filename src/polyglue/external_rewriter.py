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


# Replaces every type one source file writes with the name of an external type, or the alias an import gives it, by the external type's representation, and records the first use of each external type in each position.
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
        current = replace(node, arguments=arguments) if any(new is not old for new, old in zip(arguments, node.arguments, strict=True)) else node

        if node.builtin or node.name[-1] not in self.names:
            return current

        identity = self.scope.resolve(node.name, node.span)
        declaration = self.scope.symbols[identity]

        if not isinstance(declaration.body, ExternalBody):
            return current

        if node.arguments:
            raise SemanticError("TYPE_ARITY", f"Type {'.'.join(node.name)} expects 0 arguments, found {len(node.arguments)}", node.span)

        self.uses.setdefault((self.scope.header.name, identity, position), node.span)
        return replace(declaration.body.representation, span=node.span, external=identity)
