from dataclasses import dataclass

from polyglue.literal_expression import LiteralExpression
from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class AnnotationArgument:
    name: str | None
    value: LiteralExpression
    span: SourceSpan
