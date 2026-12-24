from dataclasses import dataclass

from polyglue.type_expression import TypeExpression


# The symbol an external type adds to its module, which stands for its canonical representation wherever the IDL names it.
@dataclass(frozen=True, slots=True)
class ExternalBody:
    representation: TypeExpression
    # Without an adapter on any target, the external type is only another name of its representation.
    adapted: bool
