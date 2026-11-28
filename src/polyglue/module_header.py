from dataclasses import dataclass

from polyglue.import_declaration import ImportDeclaration
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata


@dataclass(frozen=True, slots=True)
class ModuleHeader:
    name: tuple[str, ...]
    imports: tuple[ImportDeclaration, ...]
    metadata: SyntaxMetadata

    @property
    def span(self) -> SourceSpan:
        return self.metadata.span
