from dataclasses import dataclass

from polyglue.literal_expression import LiteralExpression
from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class ConstantBody:
    type: TypeExpression
    value: LiteralExpression
