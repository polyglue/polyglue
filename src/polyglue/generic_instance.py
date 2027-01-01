from collections.abc import Mapping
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

    # The template arguments this instance has in C++, where an external type is the type its adapter converts, or its representation without one.
    def cpp_arguments(self, adapted: Mapping[tuple[str, ...], str]) -> tuple[str, ...]:
        return tuple(GenericInstance.cpp_argument(argument, adapted) for argument in self.arguments)

    @staticmethod
    def cpp_argument(expression: TypeExpression, adapted: Mapping[tuple[str, ...], str]) -> str:
        name = adapted.get(expression.external, ".".join(expression.name))
        return f"{name}<{', '.join(GenericInstance.cpp_argument(argument, adapted) for argument in expression.arguments)}>"

    @staticmethod
    def spell(expression: TypeExpression) -> str:
        name = ".".join(expression.external or expression.name)

        if not expression.arguments:
            return name

        return f"{name}<{', '.join(GenericInstance.spell(argument) for argument in expression.arguments)}>"
