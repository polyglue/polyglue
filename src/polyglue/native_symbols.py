from collections.abc import Iterator, Mapping

from polyglue.native_interface import NativeInterface
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The names an async operation's start function derives for its arguments, completion, delivery and result.
ASYNC_SUFFIXES = (
    "arguments",
    "arguments_destroy",
    "complete",
    "completion",
    "completion_deliver",
    "completion_ready",
    "completion_release",
    "completion_state",
    "contract",
    "copy",
    "deliver",
    "destroy",
    "entry",
    "fail",
    "materialize",
    "observing",
    "result_destroy",
    "start",
    "start_completion",
    "start_completion_tracked",
    "take",
)
STATIC_ASYNC_SUFFIXES = ("observing", "start", "start_completion", "take")
STREAM_SUFFIXES = ("destroy", "event", "event_clear", "offer", "take")
HEADER_SUFFIXES = ("H", "HPP", "ALIGNOF", "STATIC_ASSERT", "ZERO")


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

    for suffix in HEADER_SUFFIXES:
        yield f"{plan.guard}_{suffix}", f"the header of module {module}", None

    for definition in plan.enums:
        owner = f"{definition.type.nominal} {describe(definition.type)}"
        yield definition.type.c_name, owner, definition.type.identity

        for member in definition.members:
            yield member.c_name, f"{owner} member {member.logical_name}", definition.type.identity

    for constant in plan.constants:
        yield constant.c_name, f"constant {module}.{constant.logical_name}", (*plan.module, constant.logical_name)

    for alias in plan.aliases:
        yield alias.c_name, f"alias {module}.{alias.cpp_name}", None

    for record in plan.records:
        owner = f"{'variant' if record.type.variant else 'record'} {describe(record.type)}"
        yield from type_symbols(record.type, owner, record.type.identity)

        if record.type.variant:
            yield from ((f"{record.type.c_name}_{case.c_name}".upper(), owner, record.type.identity) for case in record.fields)

    # A collection, optional or result is declared by every module that uses it, under the module's own prefix.
    for native_type in composite_types(plan):
        yield from type_symbols(native_type, f"{describe(native_type)} in module {module}", None)

    for stream in plan.streams:
        owner = f"{describe(stream)} in module {module}"
        yield stream.stream, owner, None
        yield from ((f"{stream.stream}_{suffix}", owner, None) for suffix in STREAM_SUFFIXES)

    for interface in plan.interfaces:
        yield from interface_symbols(interface)


def composite_types(plan: NativePlan) -> Iterator[NativeType]:
    operations = tuple(operation for interface in plan.interfaces for operation in (*interface.operations, *interface.statics))
    pending = [
        *(value for value in plan.value_layouts if isinstance(value, NativeType)),
        *plan.arrays,
        *plan.lists,
        *plan.results,
        *(field.type for record in plan.records for field in record.fields),
        *(argument.type for operation in operations for argument in operation.arguments),
        *(operation.result for operation in operations),
        *(constant.type for constant in plan.constants),
    ]
    seen: set[tuple[str, str]] = set()

    while pending:
        native_type = pending.pop()
        children = (native_type.optional_payload, native_type.array_element, native_type.list_element, native_type.record_element, native_type.set_key, native_type.map_value, *native_type.result_arguments)
        pending.extend(child for child in children if child is not None)
        composite = any(child is not None for child in children)

        key = (native_type.c_name, describe(native_type))

        if composite and native_type.c_name.startswith(f"{plan.prefix}_") and key not in seen:
            seen.add(key)
            yield native_type


def interface_symbols(interface: NativeInterface) -> Iterator[tuple[str, str, tuple[str, ...] | None]]:
    identity = tuple(interface.identity.split("."))
    owner = f"the static operations of {interface.statics_of}" if interface.statics_of else f"{'callback' if interface.callback else 'interface'} {interface.identity}"
    names = []

    if not interface.pure_static:
        names.extend(("table", "contract", "bind"))

    if not interface.pure_static and not interface.callback:
        names.append("service_key")

    if interface.statics_of:
        names.append("provider")

    yield from ((f"{interface.c_name}_{name}", owner, identity) for name in names)

    for operation in (*interface.operations, *interface.statics):
        operation_owner = f"operation {interface.identity}.{operation.logical_name}"
        yield operation.function, operation_owner, identity

        if operation.result.owned_name:
            yield f"{operation.function}_submit", operation_owner, identity

        # The async helpers of a static operation belong to its statics provider, and the interface keeps only the functions that start it and take its result.
        if operation.async_prefix and operation in interface.statics:
            yield from ((f"{operation.function}_{suffix}", operation_owner, identity) for suffix in STATIC_ASYNC_SUFFIXES)
        elif operation.async_prefix:
            yield from ((f"{operation.async_prefix}_{suffix}", operation_owner, identity) for suffix in ASYNC_SUFFIXES)


def type_symbols(native_type: NativeType, owner: str, identity: tuple[str, ...] | None) -> Iterator[tuple[str, str, tuple[str, ...] | None]]:
    yield native_type.c_name, owner, identity

    if native_type.owned_name and native_type.owned_name != "polyglue_token":
        yield native_type.owned_name, owner, identity
        yield f"{native_type.owned_name}_clear", owner, identity

    if native_type.optional_payload is not None:
        yield f"{native_type.c_name}_some", owner, identity
        yield f"{native_type.c_name}_none", owner, identity

    if native_type.result_arguments:
        yield f"{native_type.c_name}_success", owner, identity
        yield f"{native_type.c_name}_failure", owner, identity

    if native_type.map_value is not None:
        yield f"{native_type.c_name}_entry", owner, identity
        yield f"{native_type.c_name}_owned_entry", owner, identity


# The IDL spelling of a type, which names the owner of a generated name.
def describe(native_type: NativeType) -> str:
    if native_type.optional_payload is not None:
        return f"optional<{describe(native_type.optional_payload)}>"

    if native_type.result_arguments:
        return f"Result<{', '.join(describe(argument) for argument in native_type.result_arguments)}>"

    if native_type.stream_element is not None:
        return f"Stream<{describe(native_type.stream_element)}>"

    if native_type.map_value is not None:
        assert native_type.set_key is not None
        return f"map<{describe(native_type.set_key)}, {describe(native_type.map_value)}>"

    if native_type.set_key is not None:
        return f"set<{describe(native_type.set_key)}>"

    element = native_type.record_element or native_type.list_element or native_type.array_element

    if element is not None:
        return f"{native_type.identity[0]}<{describe(element)}>"

    return ".".join(native_type.identity)
