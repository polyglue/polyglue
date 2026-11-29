from collections.abc import Mapping
from collections.abc import Set as AbstractSet

from polyglue.declaration import Declaration
from polyglue.import_binding import ImportBinding
from polyglue.module_header import ModuleHeader
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


def bind_imports(header: ModuleHeader, symbols: Mapping[tuple[str, ...], Declaration], modules: AbstractSet[tuple[str, ...]], reachable: AbstractSet[tuple[str, ...]]) -> dict[str, ImportBinding]:
    bindings: dict[str, ImportBinding] = {}

    for declaration in header.imports:
        path = declaration.path
        span = declaration.span

        if declaration.members:
            _check_module(path, header.name, modules, reachable, span)

            for member in declaration.members:
                identity = (*path, member)
                _check_symbol(identity, header.name, symbols, modules, reachable, span)
                _bind(member, ImportBinding(identity, False, span), header.name, symbols, bindings)

            continue

        if declaration.alias is not None and path in modules and path in symbols:
            raise SemanticError("AMBIGUOUS_IMPORT", f"Import identifies both a module and a symbol: {'.'.join(path)}", span, (symbols[path].span,))

        if path in modules and path not in symbols:
            if declaration.alias is None:
                raise SemanticError("MODULE_ALIAS_REQUIRED", f"Module import requires an alias: {'.'.join(path)}", span)

            _check_module(path, header.name, modules, reachable, span)
            _bind(declaration.alias, ImportBinding(path, True, span), header.name, symbols, bindings)
            continue

        _check_symbol(path, header.name, symbols, modules, reachable, span)
        name = declaration.alias or path[-1]
        _bind(name, ImportBinding(path, False, span), header.name, symbols, bindings)

    return bindings


def resolve_symbol(name: tuple[str, ...], header: ModuleHeader, bindings: Mapping[str, ImportBinding], symbols: Mapping[tuple[str, ...], Declaration], modules: AbstractSet[tuple[str, ...]], reachable: AbstractSet[tuple[str, ...]], span: SourceSpan) -> tuple[str, ...]:
    binding = bindings.get(name[0])

    if len(name) == 1:
        if binding is not None:
            if binding.is_module:
                raise SemanticError("MODULE_NOT_SYMBOL", f"Module alias is not a declaration: {name[0]}", span, (binding.span,))

            return binding.identity

        identity = (*header.name, name[0])
    elif len(name) == 2 and binding is not None and binding.is_module:
        identity = (*binding.identity, *name[1:])

        if name in symbols and name != identity:
            raise SemanticError("AMBIGUOUS_REFERENCE", f"Reference matches a module alias and a qualified symbol: {'.'.join(name)}", span, (binding.span, symbols[name].span))
    else:
        identity = name

    _check_symbol(identity, header.name, symbols, modules, reachable, span)
    return identity


def _check_module(module: tuple[str, ...], current: tuple[str, ...], modules: AbstractSet[tuple[str, ...]], reachable: AbstractSet[tuple[str, ...]], span: SourceSpan) -> None:
    if module not in modules:
        raise SemanticError("UNKNOWN_MODULE", f"Unknown module: {'.'.join(module)}", span)

    if module != current and module not in reachable:
        raise SemanticError("UNDECLARED_DEPENDENCY", f"Module is not a declared dependency: {'.'.join(module)}", span)


def _check_symbol(identity: tuple[str, ...], current: tuple[str, ...], symbols: Mapping[tuple[str, ...], Declaration], modules: AbstractSet[tuple[str, ...]], reachable: AbstractSet[tuple[str, ...]], span: SourceSpan) -> None:
    module = identity[:-1]
    _check_module(module, current, modules, reachable, span)
    symbol = symbols.get(identity)

    if symbol is None:
        raise SemanticError("UNKNOWN_SYMBOL", f"Unknown declaration: {'.'.join(identity)}", span)

    if module != current and not symbol.public:
        raise SemanticError("PRIVATE_SYMBOL", f"Private declaration is inaccessible: {'.'.join(identity)}", span, (symbol.span,))


def _bind(name: str, binding: ImportBinding, current: tuple[str, ...], symbols: Mapping[tuple[str, ...], Declaration], bindings: dict[str, ImportBinding]) -> None:
    local = symbols.get((*current, name))
    previous = bindings.get(name)

    if local is not None:
        raise SemanticError("IMPORT_CONFLICT", f"Import conflicts with a module declaration: {name}", binding.span, (local.span,))

    if previous is not None:
        raise SemanticError("IMPORT_CONFLICT", f"Duplicate import binding: {name}", binding.span, (previous.span,))

    bindings[name] = binding
