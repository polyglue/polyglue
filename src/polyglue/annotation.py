from dataclasses import dataclass

from polyglue.annotation_argument import AnnotationArgument
from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class Annotation:
    name: tuple[str, ...]
    arguments: tuple[AnnotationArgument, ...]
    span: SourceSpan
