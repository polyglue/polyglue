from dataclasses import dataclass

from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class GenericParameter:
    name: str
    span: SourceSpan
