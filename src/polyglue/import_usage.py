from dataclasses import fields, is_dataclass

from polyglue.literal_expression import LiteralExpression
from polyglue.source_scope import SourceScope
from polyglue.source_unit import SourceUnit
from polyglue.source_warning import SourceWarning
from polyglue.type_expression import TypeExpression


class ImportUsage:
    # The names a file imports and never writes, in the order of its imports.
    @staticmethod
    def unused(unit: SourceUnit, scope: SourceScope) -> tuple[SourceWarning, ...]:
        if not scope.bindings:
            return ()

        named = ImportUsage.named(unit)
        return tuple(SourceWarning("UNUSED_IMPORT", f"Import {name} is never used", unit.header.name, binding.span) for name, binding in scope.bindings.items() if name not in named)

    # The first segment of every type and value name the declarations write, which is the only place an import can be used.
    @staticmethod
    def named(unit: SourceUnit) -> set[str]:
        names = set()
        pending: list[object] = [unit.declarations]

        while pending:
            node = pending.pop()

            if isinstance(node, tuple):
                pending.extend(node)
            elif isinstance(node, TypeExpression):
                names.add(node.name[0])
                pending.append(node.arguments)
            elif isinstance(node, LiteralExpression):
                names.update(node.reference[:1])
                pending.append(node.children)
            elif is_dataclass(node):
                pending.extend(getattr(node, item.name) for item in fields(node))

        return names
