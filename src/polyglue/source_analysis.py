from collections.abc import Mapping
from dataclasses import dataclass

from polyglue.declaration_header import DeclarationHeader
from polyglue.source_scope import SourceScope
from polyglue.source_unit import SourceUnit


@dataclass(frozen=True, slots=True)
class SourceAnalysis:
    units: tuple[SourceUnit, ...]
    symbols: Mapping[tuple[str, ...], DeclarationHeader]
    scopes: tuple[SourceScope, ...]
