from dataclasses import dataclass

from polyglue.declaration import Declaration
from polyglue.module_header import ModuleHeader


@dataclass(frozen=True, slots=True)
class SourceUnit:
    header: ModuleHeader
    declarations: tuple[Declaration, ...]
    # The hash of the exact text this unit was parsed from.
    digest: str
