from dataclasses import dataclass

from polyglue.literal_kind import LiteralKind
from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class LiteralExpression:
    kind: LiteralKind
    token: str | None
    reference: tuple[str, ...]
    children: tuple['LiteralExpression', ...]
    span: SourceSpan
