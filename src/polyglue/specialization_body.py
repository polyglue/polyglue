from dataclasses import dataclass

from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class SpecializationBody:
    target: TypeExpression
