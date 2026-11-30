from collections.abc import Iterable, Mapping
from types import MappingProxyType

from polyglue.declaration import Declaration
from polyglue.semantic_error import SemanticError
from polyglue.source_unit import SourceUnit


def index_symbols(units: Iterable[SourceUnit], *, max_declarations: int = 100_000, chains: Mapping[tuple[str, ...], str] | None = None) -> Mapping[tuple[str, ...], Declaration]:
    if max_declarations <= 0:
        raise ValueError("The declaration limit must be positive")

    symbols: dict[tuple[str, ...], Declaration] = {}
    ordered_units = sorted(units, key=lambda unit: (unit.header.name, unit.header.span.source_name))

    for unit in ordered_units:
        for declaration in unit.declarations:
            identity = (*unit.header.name, declaration.name)
            previous = symbols.get(identity)

            if previous is not None:
                raise SemanticError("DUPLICATE_SYMBOL", f"Duplicate declaration: {'.'.join(identity)}", declaration.span, (previous.span,))

            if len(symbols) >= max_declarations:
                chain = f" (module chain: {chains[unit.header.name]})" if chains else ""
                raise SemanticError("DECLARATION_LIMIT", f"Resolved declaration limit exceeded{chain}", declaration.span)

            symbols[identity] = declaration

    return MappingProxyType(symbols)
