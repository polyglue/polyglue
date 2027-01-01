from dataclasses import dataclass

from polyglue.import_declaration import ImportDeclaration
from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class ModuleHeader:
    name: tuple[str, ...]
    imports: tuple[ImportDeclaration, ...]
    span: SourceSpan
