from dataclasses import dataclass

from polyglue.declaration_kind import DeclarationKind
from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class DeclarationHeader:
    name: str
    kind: DeclarationKind
    public: bool
    span: SourceSpan
