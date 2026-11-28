from dataclasses import dataclass

from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class Parameter:
    name: str
    type: TypeExpression
    metadata: SyntaxMetadata
