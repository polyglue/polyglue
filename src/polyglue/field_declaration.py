from dataclasses import dataclass

from polyglue.literal_expression import LiteralExpression
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class FieldDeclaration:
    name: str
    type: TypeExpression
    default: LiteralExpression | None
    metadata: SyntaxMetadata
