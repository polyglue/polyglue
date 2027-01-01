from collections.abc import Iterator, Mapping

from polyglue.native_interface import NativeInterface
from polyglue.native_plan import NativePlan
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


# Generated C names carry no category words, so a record, an operation and a collection type can derive one name. Every name a module's headers declare is owned by one declaration, and the modules a header includes share one namespace.
class NativeSymbols:
    def __init__(self) -> None:
        self.owners: dict[str, tuple[str, SourceSpan | None]] = {}
        # The sealed interfaces of every module lowered so far, so an interface can inherit a base from a module it imports.
        self.interfaces: dict[tuple[str, ...], NativeInterface] = {}

    def add(self, name: str, owner: str, span: SourceSpan | None, fallback: SourceSpan) -> None:
        earlier = self.owners.get(name)

        if earlier is not None and earlier[0] != owner:
            related = () if earlier[1] is None else (earlier[1],)
            raise SemanticError("NATIVE_NAME", f"The generated C name {name} of {owner} collides with the same name of {earlier[0]}. Rename one of them or set @c.name.", span or fallback, related)

        self.owners.setdefault(name, (owner, span))

    def declare(self, plan: NativePlan, spans: Mapping[tuple[str, ...], SourceSpan], fallback: SourceSpan) -> None:
        for name, owner, identity in plan_symbols(plan):
            self.add(name, owner, None if identity is None else spans.get(identity), fallback)

        self.interfaces.update((tuple(interface.identity.split(".")), interface) for interface in plan.interfaces)


def plan_symbols(plan: NativePlan) -> Iterator[tuple[str, str, tuple[str, ...] | None]]:
    module = ".".join(plan.module)

    yield f"{plan.prefix}_wire_contract", f"module {module}", None

    for definition in plan.enums:
        owner = f"{definition.type.nominal} {'.'.join(definition.type.identity)}"
        yield definition.type.c_name, owner, definition.type.identity

        for member in definition.members:
            yield member.c_name, f"{owner} member {member.logical_name}", definition.type.identity

    for constant in plan.constants:
        yield constant.c_name, f"constant {module}.{constant.logical_name}", (*plan.module, constant.logical_name)

    for interface in plan.interfaces:
        for constant in interface.constants:
            yield constant.c_name, f"constant {interface.identity}.{constant.logical_name}", (*interface.identity.split("."), constant.logical_name)

    for alias in plan.aliases:
        yield alias.c_name, f"alias {module}.{alias.cpp_name}", None

    for record in plan.records:
        owner = f"{'variant' if record.type.variant else 'record'} {'.'.join(record.type.identity)}"
        yield record.type.c_name, owner, record.type.identity

        if record.type.variant:
            yield from ((f"{record.type.c_name}_{case.c_name}".upper(), owner, record.type.identity) for case in record.fields)

    for interface in plan.interfaces:
        yield from interface_symbols(interface)


def interface_symbols(interface: NativeInterface) -> Iterator[tuple[str, str, tuple[str, ...] | None]]:
    identity = tuple(interface.identity.split("."))
    owner = f"{'callback' if interface.callback else 'interface'} {interface.identity}"
    names = ("ref", "implement", "call", "wire_implement", "wire_call") if interface.callback else () if interface.pure_static else ("ref", "table", "implement", "wire_implement", "wire_key", "wire_identity", *(("key",) if interface.base is not None else ()))

    # An interface has no C type of its own, and a callback is the type of its function.
    if interface.callback:
        yield interface.c_name, owner, identity

    yield from ((f"{interface.c_name}_{name}", owner, identity) for name in names)

    # A callback has one function to call it, and an interface one for each operation.
    for operation in () if interface.callback else (*interface.operations, *interface.statics):
        operation_owner = f"operation {interface.identity}.{operation.logical_name}"
        yield operation.function, operation_owner, identity
        yield f"{operation.function}_wire", operation_owner, identity

        if operation in interface.statics and "c" in interface.implementations:
            yield f"{operation.function}_implementation", operation_owner, identity
