from dataclasses import dataclass

from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class ImportDeclaration:
    path: tuple[str, ...]
    alias: str | None
    members: tuple[str, ...]
    span: SourceSpan
