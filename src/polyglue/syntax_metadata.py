from dataclasses import dataclass

from polyglue.annotation import Annotation
from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class SyntaxMetadata:
    documentation: tuple[str, ...]
    annotations: tuple[Annotation, ...]
    span: SourceSpan
