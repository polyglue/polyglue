from dataclasses import dataclass

from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class ImplementationMarker:
    language: str
    span: SourceSpan
