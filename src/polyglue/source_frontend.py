from collections.abc import Iterable, Mapping
from types import MappingProxyType

from polyglue.annotation_validation import validate_annotations
from polyglue.compiler_limits import DEFAULT_LIMITS, CompilerLimits
from polyglue.dependency_graph import dependency_closure
from polyglue.external_resolution import bind_external_types, resolve_external_types
from polyglue.external_type import ExternalType
from polyglue.generic_expansion import expand_generic_instances
from polyglue.import_usage import ImportUsage
from polyglue.inheritance_validation import validate_interface_inheritance
from polyglue.literal_validation import validate_declaration_literals
from polyglue.member_validation import validate_declaration_members
from polyglue.operation_resolution import resolve_interface_operations
from polyglue.overload_validation import validate_source_overloads
from polyglue.reference_type_validation import validate_reference_types
from polyglue.semantic_error import SemanticError
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_discovery import discover_sources
from polyglue.source_loader import load_source_units
from polyglue.source_module import SourceModule
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_type_key import resolve_specialization_keys
from polyglue.source_value_evaluation import evaluate_source_values
from polyglue.symbol_table import index_symbols
from polyglue.type_validation import validate_declaration_types
from polyglue.value_layout_validation import validate_value_layouts
from polyglue.value_references import bind_value_references


# The warnings cover the roots, or the modules a caller names when it generates more than them.
def analyze_sources(modules: Mapping[tuple[str, ...], SourceModule], roots: Iterable[tuple[str, ...]], limits: CompilerLimits = DEFAULT_LIMITS, externals: Mapping[tuple[str, ...], ExternalType] = MappingProxyType({}), warned: Iterable[tuple[str, ...]] | None = None) -> SourceAnalysis:
    selected_roots = sorted(set(roots))
    if not selected_roots:
        raise ValueError("Select at least one source module")

    graph = MappingProxyType({name: frozenset(module.dependencies) for name, module in modules.items()})
    reported = frozenset(selected_roots if warned is None else warned)
    selected = set()

    for name in selected_roots:
        if name not in modules:
            raise SemanticError("UNKNOWN_MODULE", f"Unknown selected module: {'.'.join(name)}", SourceSpan("<selection>", 1, 1, 1, 1, 0, 0))

        manifest = modules[name].manifest
        span = SourceSpan(manifest.as_posix(), 1, 1, 1, 1, 0, 0)
        selected.update(dependency_closure(graph, name, span))
        selected.add(name)

    selected_graph = MappingProxyType({name: graph[name] for name in sorted(selected)})
    chains = module_chains(selected_graph, selected_roots)
    sources = {}

    for name in selected_graph:
        module = modules[name]
        sources[name] = discover_sources(module.manifest, module.sources, excludes=module.excludes)

    units = load_source_units(sources, max_file_bytes=limits.max_text_input_bytes, max_total_bytes=limits.max_total_input_bytes, max_depth=limits.max_syntax_depth, chains=chains)
    symbols = index_symbols(units, max_declarations=limits.max_declarations, chains=chains)
    bound = bind_external_types(externals, symbols)
    scopes = tuple(SourceScope.from_graph(unit.header, bound, selected_graph) for unit in units)
    # The representation replaces the name of an external type below, so the imports are compared with the names the files write.
    unused = [warning for unit, scope in zip(units, scopes, strict=True) if unit.header.name in reported for warning in ImportUsage.unused(unit, scope)]
    warnings = tuple(sorted(unused, key=lambda warning: (warning.span.source_name, warning.span.start_offset, warning.code, warning.message)))
    units, external_uses = resolve_external_types(units, scopes, frozenset(external.name for external in externals.values()))

    # A declaration reached by its name must be the rewritten one, such as the target of an alias or a field of a generic record.
    if external_uses:
        symbols = index_symbols(units, max_declarations=limits.max_declarations, chains=chains)
        bound = MappingProxyType({**bound, **symbols})
        scopes = tuple(SourceScope.from_graph(unit.header, bound, selected_graph) for unit in units)

    validate_annotations(units)
    static_interfaces = validate_interface_inheritance(units, scopes)

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            validate_declaration_types(declaration, scope, static_interfaces)
            validate_declaration_members(declaration)
            validate_declaration_literals(declaration)

    aliases = resolve_specialization_keys(units, scopes)
    instances = expand_generic_instances(units, scopes, max_specializations=limits.max_specializations, max_depth=limits.max_specialization_depth)

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            validate_source_overloads(declaration, scope, aliases)

    operations = resolve_interface_operations(units, scopes, aliases)
    validate_value_layouts(units, scopes)
    references = bind_value_references(units, scopes)
    validate_reference_types(units, scopes, references, aliases)
    scalar_values, collection_values = evaluate_source_values(units, scopes, references, aliases)
    return SourceAnalysis(units, symbols, scopes, scalar_values, collection_values, operations, instances, external_uses, MappingProxyType(dict(externals)), warnings)


# Limit diagnostics name the dependency path that brought a module into the invocation.
def module_chains(graph: Mapping[tuple[str, ...], frozenset[tuple[str, ...]]], roots: Iterable[tuple[str, ...]]) -> dict[tuple[str, ...], str]:
    chains = {root: (root,) for root in roots}
    pending = list(chains)

    while pending:
        module = pending.pop(0)

        for dependency in sorted(graph[module]):
            if dependency not in chains:
                chains[dependency] = (*chains[module], dependency)
                pending.append(dependency)

    return {module: " -> ".join(".".join(name) for name in chain) for module, chain in chains.items()}
