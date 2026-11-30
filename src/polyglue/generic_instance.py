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
