from dataclasses import dataclass

from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class TypeExpression:
    name: tuple[str, ...]
    builtin: bool
    arguments: tuple['TypeExpression', ...]
    span: SourceSpan
