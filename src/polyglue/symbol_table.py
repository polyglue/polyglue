from collections.abc import Iterable, Mapping
from types import MappingProxyType

from polyglue.declaration_header import DeclarationHeader
from polyglue.semantic_error import SemanticError
from polyglue.source_unit import SourceUnit


def index_symbols(units: Iterable[SourceUnit], *, max_declarations: int = 100_000) -> Mapping[tuple[str, ...], DeclarationHeader]:
    if max_declarations <= 0:
        raise ValueError("The declaration limit must be positive")

    symbols: dict[tuple[str, ...], DeclarationHeader] = {}
    ordered_units = sorted(units, key=lambda unit: (unit.header.name, unit.header.span.source_name))

    for unit in ordered_units:
        for declaration in unit.declarations:
            identity = (*unit.header.name, declaration.name)
            previous = symbols.get(identity)

            if previous is not None:
                raise SemanticError("DUPLICATE_SYMBOL", f"Duplicate declaration: {'.'.join(identity)}", declaration.span, (previous.span,))

            if len(symbols) >= max_declarations:
                raise SemanticError("DECLARATION_LIMIT", "Resolved declaration limit exceeded", declaration.span)

            symbols[identity] = declaration

    return MappingProxyType(symbols)
