from dataclasses import dataclass

from polyglue.declaration_header import DeclarationHeader
from polyglue.module_header import ModuleHeader


@dataclass(frozen=True, slots=True)
class SourceUnit:
    header: ModuleHeader
    declarations: tuple[DeclarationHeader, ...]
