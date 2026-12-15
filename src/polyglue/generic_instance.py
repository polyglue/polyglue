from dataclasses import dataclass

from polyglue.source_span import SourceSpan
from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class GenericInstance:
    name: str
    definition: tuple[str, ...]
    owner: tuple[str, ...]
    explicit: bool
    span: SourceSpan
    # The arguments name every declaration by its full identity, so they resolve from the owner module.
    arguments: tuple[TypeExpression, ...]

    # Each argument spelled with the full identity of every declaration it names, as the manifest records it.
    @property
    def argument_names(self) -> tuple[str, ...]:
        return tuple(GenericInstance.spell(argument) for argument in self.arguments)

    @staticmethod
    def spell(expression: TypeExpression) -> str:
        name = ".".join(expression.name)

        if not expression.arguments:
            return name

        return f"{name}<{', '.join(GenericInstance.spell(argument) for argument in expression.arguments)}>"
