from collections.abc import Callable, Mapping
from dataclasses import dataclass, field
from types import MappingProxyType

from polyglue.callable_signature import CallableSignature
from polyglue.constant_body import ConstantBody
from polyglue.generic_instance import GenericInstance
from polyglue.interface_body import InterfaceBody
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.specialization_body import SpecializationBody
from polyglue.type_expression import TypeExpression
from polyglue.type_position import TypePosition
from polyglue.type_validation import argument_position, callable_types, check_builtin_position, check_nominal_position
from polyglue.variant_body import VariantBody

# Bounds of one type with its aliases and type arguments expanded. Every target can generate a type within them, and a few lines of nested generics can otherwise name a type of any size.
MAX_TYPE_DEPTH = 16
MAX_TYPE_PARTS = 256


@dataclass(frozen=True, slots=True)
class Binding:
    expression: TypeExpression
    scope: SourceScope
    environment: "Mapping[str, Binding]"


@dataclass(slots=True)
class Usage:
    definition: tuple[str, ...]
    span: SourceSpan
    arguments: tuple[TypeExpression, ...]
    modules: set[tuple[str, ...]] = field(default_factory=set)
    uses: dict[tuple[str, ...], SourceSpan] = field(default_factory=dict)
    explicit: dict[tuple[str, ...], SourceSpan] = field(default_factory=dict)


# Every concrete generic use is expanded with its arguments substituted, so a type that is legal as an
# argument but illegal where the record places it fails at the use site with the expansion chain.
def expand_generic_instances(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...], *, max_specializations: int = 10_000, max_depth: int = 128) -> Mapping[str, GenericInstance]:
    declaration_scopes = {(*unit.header.name, declaration.name): scope for unit, scope in zip(units, scopes, strict=True) for declaration in unit.declarations}
    usages: dict[str, Usage] = {}
    expanded: set[tuple[str, tuple[str, ...]]] = set()
    pending: list[tuple[TypeExpression, SourceScope, Mapping[str, Binding], TypePosition, tuple[str, ...], tuple[str, ...], tuple[str, ...] | None]] = []

    for unit, scope in zip(units, scopes, strict=True):
        for declaration in unit.declarations:
            body = declaration.body
            module = unit.header.name

            if isinstance(body, SpecializationBody):
                check_type_size(body.target, scope, {}, declaration_scopes)
                pending.append((body.target, scope, {}, TypePosition.VALUE, (), module, module))
                continue

            for expression, position in expressions(body):
                check_type_size(expression, scope, {}, declaration_scopes)
                pending.append((expression, scope, {}, position, (), module, None))

            if isinstance(body, RecordBody) and body.parameters:
                parameters = frozenset(parameter.name for parameter in body.parameters)

                for field_declaration in body.fields:
                    check_type_size(field_declaration.type, scope, {}, declaration_scopes, parameters)

    while pending:
        node, scope, environment, position, chain, module, explicit = pending.pop()

        if not node.builtin and len(node.name) == 1 and node.name[0] in environment:
            binding = environment[node.name[0]]
            pending.append((binding.expression, binding.scope, binding.environment, position, chain, module, None))
            continue

        # Type validation already checked every position outside an expansion.
        if node.builtin:
            if chain:
                check_in_chain(chain, check_builtin_position, node, position)

            pending.extend((argument, scope, environment, argument_position(node, index), chain, module, None) for index, argument in enumerate(node.arguments))
            continue

        identity = scope.resolve(node.name, node.span)
        target = scope.symbols[identity]

        if isinstance(target.body, SpecializationBody):
            pending.append((target.body.target, declaration_scopes[identity], {}, position, chain, module, explicit))
            continue

        if chain:
            check_in_chain(chain, check_nominal_position, target, node, position)

        if not isinstance(target.body, RecordBody) or not target.body.parameters:
            continue

        name, modules = render(node, scope, environment, declaration_scopes)
        chain = (*chain, name)

        if len(chain) > max_depth:
            raise SemanticError("SPECIALIZATION_LIMIT", f"Generic expansion exceeds the depth limit of {max_depth}: {' -> '.join(chain)}", node.span)

        usage = usages.get(name)

        if usage is None:
            if len(usages) == max_specializations:
                raise SemanticError("SPECIALIZATION_LIMIT", f"Specialization count exceeds the limit of {max_specializations}", node.span)

            arguments = tuple(absolute(argument, scope, environment, declaration_scopes) for argument in node.arguments)
            usage = usages[name] = Usage(identity, node.span, arguments, modules)

        usage.uses.setdefault(module, node.span)

        if explicit is not None:
            usage.explicit.setdefault(explicit, node.span)

        # Each module that uses an instance also uses the instances inside it, so the owner of those is found among all of them.
        if (name, module) in expanded:
            continue

        expanded.add((name, module))
        definition_scope = declaration_scopes[identity]
        bindings = {parameter.name: bind(argument, scope, environment) for parameter, argument in zip(target.body.parameters, node.arguments, strict=True)}

        for field_declaration in target.body.fields:
            check_in_chain(chain, check_type_size, field_declaration.type, definition_scope, bindings, declaration_scopes)
            pending.append((field_declaration.type, definition_scope, bindings, TypePosition.VALUE, chain, module, None))

    reach = {scope.header.name: scope.reachable | {scope.header.name} for scope in scopes}
    return MappingProxyType({name: owner(name, usage, reach) for name, usage in sorted(usages.items())})


# An argument that only passes a parameter on takes its binding, so a chain of generic records never grows a chain of bindings.
def bind(argument: TypeExpression, scope: SourceScope, environment: Mapping[str, Binding]) -> Binding:
    passed = environment.get(argument.name[0]) if not argument.builtin and len(argument.name) == 1 else None
    return passed if passed is not None else Binding(argument, scope, environment)


# The walk stops at the first part over a bound, so a type that doubles at every level is rejected without being built.
def check_type_size(root: TypeExpression, scope: SourceScope, environment: Mapping[str, Binding], declaration_scopes: Mapping[tuple[str, ...], SourceScope], parameters: frozenset[str] = frozenset()) -> None:
    pending = [(root, scope, environment, 1)]
    parts = 0

    while pending:
        node, current_scope, current_environment, depth = pending.pop()

        if not node.builtin and len(node.name) == 1 and node.name[0] in current_environment:
            binding = current_environment[node.name[0]]
            pending.append((binding.expression, binding.scope, binding.environment, depth))
            continue

        parts += 1

        if depth > MAX_TYPE_DEPTH or parts > MAX_TYPE_PARTS:
            raise SemanticError("TYPE_LIMIT", f"A type can nest {MAX_TYPE_DEPTH} levels and name {MAX_TYPE_PARTS} types, with its aliases and type arguments expanded. Put a part of it in a record", root.span)

        if not node.builtin and not (len(node.name) == 1 and node.name[0] in parameters):
            identity = current_scope.resolve(node.name, node.span)
            target = current_scope.symbols[identity].body

            if isinstance(target, SpecializationBody):
                pending.append((target.target, declaration_scopes[identity], {}, depth))
                continue

        pending.extend((argument, current_scope, current_environment, depth + 1) for argument in node.arguments)


def expressions(body: object) -> list[tuple[TypeExpression, TypePosition]]:
    if isinstance(body, RecordBody):
        return [] if body.parameters else [(field_declaration.type, TypePosition.VALUE) for field_declaration in body.fields]

    if isinstance(body, VariantBody):
        return [(case.payload, TypePosition.VALUE) for case in body.cases if case.payload is not None]

    if isinstance(body, InterfaceBody):
        return [item for method in body.methods for item in callable_types(method)] + [(constant.body.type, TypePosition.VALUE) for constant in body.constants]

    if isinstance(body, CallableSignature):
        return callable_types(body)

    return [(body.type, TypePosition.VALUE)] if isinstance(body, ConstantBody) else []


def check_in_chain(chain: tuple[str, ...], check: Callable[..., None], *arguments: object) -> None:
    try:
        check(*arguments)
    except SemanticError as error:
        raise SemanticError(error.code, f"{error} (expansion chain: {' -> '.join(chain)})", error.span, error.related) from error


def render(node: TypeExpression, scope: SourceScope, environment: Mapping[str, Binding], declaration_scopes: Mapping[tuple[str, ...], SourceScope]) -> tuple[str, set[tuple[str, ...]]]:
    output: list[str] = []
    modules: set[tuple[str, ...]] = set()
    pending: list[tuple[TypeExpression, SourceScope, Mapping[str, Binding]] | str] = [(node, scope, environment)]

    while pending:
        item = pending.pop()

        if isinstance(item, str):
            output.append(item)
            continue

        current, current_scope, current_environment = item

        if not current.builtin and len(current.name) == 1 and current.name[0] in current_environment:
            binding = current_environment[current.name[0]]
            pending.append((binding.expression, binding.scope, binding.environment))
            continue

        # An adapter gives an external type its own host type, so an instance that holds it differs from the one that holds the representation.
        if current.external:
            label = ".".join(current.external)
            modules.add(current.external[:-1])
        elif current.builtin:
            label = current.name[0]
        else:
            identity = current_scope.resolve(current.name, current.span)
            target = current_scope.symbols[identity]

            if isinstance(target.body, SpecializationBody):
                pending.append((target.body.target, declaration_scopes[identity], {}))
                continue

            label = ".".join(identity)
            modules.add(identity[:-1])

        if not current.arguments:
            output.append(label)
            continue

        pending.append(">")

        for index in range(len(current.arguments) - 1, -1, -1):
            pending.append((current.arguments[index], current_scope, current_environment))

            if index:
                pending.append(", ")

        output.append(f"{label}<")

    return "".join(output), modules


# Parameters are replaced by their bound arguments and aliases by their targets, and every declaration is named by its full identity.
def absolute(node: TypeExpression, scope: SourceScope, environment: Mapping[str, Binding], declaration_scopes: Mapping[tuple[str, ...], SourceScope]) -> TypeExpression:
    if not node.builtin and len(node.name) == 1 and node.name[0] in environment:
        binding = environment[node.name[0]]
        return absolute(binding.expression, binding.scope, binding.environment, declaration_scopes)

    arguments = tuple(absolute(argument, scope, environment, declaration_scopes) for argument in node.arguments)

    if node.builtin:
        return TypeExpression(node.name, True, arguments, node.span, node.external)

    identity = scope.resolve(node.name, node.span)
    target = scope.symbols[identity]

    if isinstance(target.body, SpecializationBody):
        return absolute(target.body.target, declaration_scopes[identity], {}, declaration_scopes)

    return TypeExpression(identity, False, arguments, node.span, node.external)


def owner(name: str, usage: Usage, reach: Mapping[tuple[str, ...], frozenset[tuple[str, ...]] | set[tuple[str, ...]]]) -> GenericInstance:
    if len(usage.explicit) > 1:
        first, second = sorted(usage.explicit)[:2]
        raise SemanticError("GENERIC_OWNER", f"Several modules specialize {name}: {'.'.join(first)} and {'.'.join(second)}", usage.explicit[second], (usage.explicit[first],))

    if usage.explicit:
        module = next(iter(usage.explicit))
        stranded = sorted(use for use in usage.uses if module not in reach[use])

        # Every module that uses the instance must reach its owner, because the owner generates it once for all of them.
        if stranded:
            raise SemanticError("GENERIC_OWNER", f"{'.'.join(module)} specializes {name}, but {'.'.join(stranded[0])} uses it without depending on {'.'.join(module)}, so specialize it in a module every use reaches", usage.uses[stranded[0]], (usage.explicit[module],))

        return GenericInstance(name, usage.definition, module, True, usage.explicit[module], usage.arguments)

    # Without a specialize the owner is the use every other use reaches, so a module generated on its own emits each instance it owns from its own sources.
    needed = usage.modules | {usage.definition[:-1]}
    nearest = [module for module in usage.uses if needed <= reach[module] and all(module in reach[use] for use in usage.uses)]

    if len(nearest) != 1:
        uses = sorted(usage.uses)
        modules = ", ".join(".".join(module) for module in uses)
        raise SemanticError("GENERIC_OWNER", f"No unique module owns {name}. Uses in {modules} compete, so add an explicit specialize", usage.uses[uses[0]], tuple(usage.uses[module] for module in uses[1:]))

    return GenericInstance(name, usage.definition, nearest[0], False, usage.span, usage.arguments)
