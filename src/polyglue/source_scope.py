from collections.abc import Mapping
from collections.abc import Set as AbstractSet
from dataclasses import dataclass
from types import MappingProxyType

from polyglue.declaration import Declaration
from polyglue.dependency_graph import dependency_closure
from polyglue.import_binding import ImportBinding
from polyglue.import_resolver import bind_imports, resolve_symbol
from polyglue.module_header import ModuleHeader
from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class SourceScope:
    header: ModuleHeader
    symbols: Mapping[tuple[str, ...], Declaration]
    modules: AbstractSet[tuple[str, ...]]
    reachable: frozenset[tuple[str, ...]]
    bindings: Mapping[str, ImportBinding]

    # The compiler owns one immutable symbol index and dependency graph for all file scopes.
    @classmethod
    def from_graph(cls, header: ModuleHeader, symbols: Mapping[tuple[str, ...], Declaration], graph: Mapping[tuple[str, ...], AbstractSet[tuple[str, ...]]]) -> "SourceScope":
        reachable = dependency_closure(graph, header.name, header.span)
        modules = graph.keys()
        bindings = bind_imports(header, symbols, modules, reachable)

        return cls(header, symbols, modules, reachable, MappingProxyType(bindings))

    def resolve(self, name: tuple[str, ...], span: SourceSpan) -> tuple[str, ...]:
        return resolve_symbol(name, self.header, self.bindings, self.symbols, self.modules, self.reachable, span)
