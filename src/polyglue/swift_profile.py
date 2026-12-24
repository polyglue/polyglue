from collections.abc import Iterable, Mapping

from polyglue.external_target import ExternalTarget
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_manifest import SourceManifest
from polyglue.source_span import SourceSpan

KEYWORDS = frozenset(
    [
        "Any",
        "Self",
        "actor",
        "any",
        "as",
        "associatedtype",
        "await",
        "borrowing",
        "break",
        "case",
        "catch",
        "class",
        "consuming",
        "continue",
        "default",
        "defer",
        "deinit",
        "do",
        "else",
        "enum",
        "extension",
        "fallthrough",
        "false",
        "fileprivate",
        "for",
        "func",
        "guard",
        "if",
        "import",
        "in",
        "init",
        "inout",
        "internal",
        "is",
        "isolated",
        "let",
        "nil",
        "nonisolated",
        "open",
        "operator",
        "package",
        "precedencegroup",
        "private",
        "protocol",
        "public",
        "repeat",
        "rethrows",
        "return",
        "self",
        "sending",
        "some",
        "static",
        "struct",
        "subscript",
        "super",
        "switch",
        "throw",
        "throws",
        "true",
        "try",
        "typealias",
        "var",
        "where",
        "while",
    ]
)

# Only the public support API and the modules the generated code names collide with a user type. The helpers only generated code uses live in the PolyGlueSupport namespace, and standard library types are written as Swift.X. PolyGlueOutput and PolyGlueTarget name the generic parameters of generated functions and of PolyGlueWeakRef.
SUPPORT_TYPES = {
    "PolyGlueCancellationSource",
    "PolyGlueCancellationToken",
    "PolyGlueData",
    "PolyGlueDate",
    "PolyGlueDuration",
    "PolyGlueErrorDetails",
    "PolyGlueOutput",
    "PolyGlueResult",
    "PolyGlueRuntimeError",
    "PolyGlueStatus",
    "PolyGlueStream",
    "PolyGlueSupport",
    "PolyGlueTarget",
    "PolyGlueTextKey",
    "PolyGlueTimestamp",
    "PolyGlueVoidResult",
    "PolyGlueWeakRef",
    "ServiceRegistry",
}
RESERVED_TYPES = SUPPORT_TYPES | {"Any", "Foundation", "PolyGlue", "Self", "Swift"}
TEMPORAL_NAMES = {"date": "PolyGlueDate", "timestamp": "PolyGlueTimestamp", "duration": "PolyGlueDuration"}
SCALAR_NAMES = {f"{prefix}{width}_t": f"{swift}{width}" for prefix, swift in (("int", "Int"), ("uint", "UInt")) for width in (8, 16, 32, 64)} | {"float": "Float", "double": "Double"}


def validate_swift(plan: NativePlan, span: SourceSpan) -> None:
    records = [swift_instance_name(record.type) if record.type.generic else record.type.cpp_name for record in plan.records]
    names = set(records) | {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums}

    # A generic instance is named from its definition and arguments, so its name can match another declaration.
    if len(names) < len(records) + len(plan.interfaces) + len(plan.enums):
        name = min(name for name in records if records.count(name) > 1 or name in {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums})
        raise SemanticError("SWIFT_NAME_COLLISION", f"Swift type name is used twice: {name}", span)

    if names & RESERVED_TYPES:
        name = min(names & RESERVED_TYPES)
        raise SemanticError("SWIFT_NAME_COLLISION", f"Swift type conflicts with the native support module: {name}", span)

    # A record or variant without capabilities is Hashable, so no field or case can take the name of its hashValue property.
    for record in plan.records:
        if not record.type.holds_capability and any(field.cpp_name[:1].lower() + field.cpp_name[1:] == "hashValue" for field in record.fields):
            raise SemanticError("SWIFT_NAME_COLLISION", f"Swift records reserve the member name hashValue: {record.type.cpp_name}", span)

    # A method reaches its provider through self, which a parameter of that name would hide.
    for interface in plan.interfaces:
        for operation in interface.operations:
            if not interface.callback and not interface.statics_of and any(argument.cpp_name == "self" for argument in operation.arguments):
                raise SemanticError("SWIFT_NAME_COLLISION", f"The parameter self of {interface.cpp_name}.{operation.cpp_name} collides with the receiver of a Swift method. Rename it with @swift.name", span)

    # A Swift protocol can refine another protocol but not a class, so an interface Swift implements cannot inherit one Swift only calls.
    for interface in plan.interfaces:
        if interface.ancestors and interface.implementable_in("swift") and not interface.ancestors[0].implementable_in("swift"):
            raise SemanticError("NATIVE_UNSUPPORTED", f"Swift implements {interface.cpp_name} but only calls its base {interface.ancestors[0].cpp_name}, so it cannot inherit it", span)


# An imported type is written as Module.Type, and Swift reads that module name as a type when a visible type has the same name.
def validate_swift_modules(plans: Iterable[NativePlan], modules: set[str], span: SourceSpan) -> None:
    for plan in plans:
        names = {swift_instance_name(record.type) if record.type.generic else record.type.cpp_name for record in plan.records} | {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums}

        if names & modules:
            name = min(names & modules)
            raise SemanticError("SWIFT_NAME_COLLISION", f"The Swift module {name} has the name of the type {'.'.join(plan.module)}.{name}, so no other module can name its types. Rename the module with targets.swift.module", span)


def swift_identifier(name: str) -> str:
    return f"`{name}`" if name in KEYWORDS else name


# An argument label of `_` omits the label at the call site, so it is never escaped.
def swift_label(name: str) -> str:
    return name if name == "_" else swift_identifier(name)


def swift_argument(name: str) -> str:
    return "" if name == "_" else f"{swift_identifier(name)}: "


# Every keyword except inout is an argument label of a call as it is.
def swift_call_label(name: str) -> str:
    return f"`{name}`" if name == "inout" else name


# A date and a variant validate what they read, so every value that holds one can fail to convert.
def swift_throwing_types(plan: NativePlan) -> set[str]:
    throwing = {definition.type.c_name for definition in plan.enums} | {result.c_name for result in plan.results} | {"polyglue_date"}
    throwing.update(record.type.c_name for record in plan.records if record.type.variant)
    throwing.update(value.c_name for value in plan.optionals)
    throwing.update(value.c_name for value in plan.record_lists)
    throwing.update(value.c_name for value in plan.keyed)

    for record in plan.records:
        if any(field.type.owned_name or field.type.c_name in throwing for field in record.fields):
            throwing.add(record.type.c_name)

    return throwing


def swift_module_name(manifest: SourceManifest) -> str:
    return manifest.swift_module or "".join(manifest.naming["swift"].words.resolve(part, "PascalCase") for part in manifest.name)


def swift_type(native_type: NativeType, call_only: frozenset[str] = frozenset(), callbacks: dict[str, NativeOperation] | None = None, external: dict[tuple[str, ...], str] | None = None, escaping: bool = False, sendable: bool = False, adapters: Mapping[tuple[str, ...], ExternalTarget] | None = None) -> str:
    # An external type with a Swift adapter is the host type its descriptor names.
    if native_type.external in (adapters or {}):
        return (adapters or {})[native_type.external].type

    # An optional closure always escapes, so one that outlives the call is only marked Sendable: a retained one, one inside a value and one an async operation holds.
    if native_type.optional_payload is not None and native_type.optional_payload.callback:
        closure = swift_closure((callbacks or {})[native_type.optional_payload.interface], call_only, external, callbacks, adapters)
        return f"(@Sendable {closure})?" if "retained" in (native_type.lifetime, native_type.optional_payload.lifetime) or native_type.optional_payload.lifetime == "stored" or escaping else f"({closure})?"

    if native_type.optional_payload is not None:
        payload = swift_type(native_type.optional_payload, call_only, callbacks, external, adapters=adapters)
        return f"({payload})?" if " " in payload else f"{payload}?"

    # A callback is a closure. A retained one and one passed to an async operation outlive the call that receives them, so only they are escaping and must be Sendable (section 13).
    if native_type.callback:
        closure = swift_closure((callbacks or {})[native_type.interface], call_only, external, callbacks, adapters)
        # A closure inside a value is stored with it, so it is Sendable like the value that holds it, and so is the result of an async operation, which crosses the task that completes it.
        if native_type.lifetime == "stored" or sendable:
            return f"@Sendable {closure}"

        return f"@escaping @Sendable {closure}" if escaping or native_type.lifetime == "retained" else closure

    # A declaration of another module is named through that module, so it never clashes with a local name.
    name = f"{(external or {})[native_type.identity]}.{native_type.cpp_name}" if native_type.identity in (external or {}) else native_type.cpp_name

    # A stream is an owning sequence that is read once (section 13).
    if native_type.stream_element is not None:
        return f"PolyGlueStream<{swift_type(native_type.stream_element, call_only, callbacks, external, adapters=adapters)}>"

    # A view borrows the caller's Data for the call, writing in place when it is mutable, and a DataRef owns shared native bytes (section 12.3).
    if native_type.buffer == "view":
        return "Foundation.Data"

    if native_type.buffer == "mutable":
        return "inout Foundation.Data"

    if native_type.buffer == "reference":
        return "PolyGlueData"

    # A weak reference names an implementation without keeping it alive, and lock() opens it as the interface while it lives.
    if native_type.weak_target is not None:
        return f"PolyGlueWeakRef<{swift_type(native_type.weak_target, call_only, callbacks, external)}>"

    # A token only observes cancellation, so it crosses as the wrapper that cannot cancel (section 13.3).
    if native_type.cancellation:
        return "PolyGlueCancellationToken"

    # A call-only interface is a final class, and an implementable one is a protocol whose implementations must be Sendable to cross languages.
    if native_type.interface:
        return name if native_type.cpp_name in call_only else f"any {name} & Swift.Sendable"

    if native_type.result_arguments:
        success, failure = native_type.result_arguments
        error = swift_type(failure, call_only, callbacks, external, adapters=adapters)

        # Swift.Result needs an error that conforms to Error, which the app's own type may not do.
        if failure.nominal == "enum" and failure.external not in (adapters or {}):
            value = "Swift.Void" if success.c_name == "void" else swift_type(success, call_only, callbacks, external, adapters=adapters)
            return f"Swift.Result<{value}, {error}>"

        if success.c_name == "void":
            return f"PolyGlueVoidResult<{error}>"

        return f"PolyGlueResult<{swift_type(success, call_only, callbacks, external, adapters=adapters)}, {error}>"

    if native_type.boolean:
        return "Swift.Bool"

    if native_type.temporal:
        return TEMPORAL_NAMES[native_type.temporal]

    if native_type.uuid:
        return "Foundation.UUID"

    # Text keys compare by their exact scalars, which a Swift String does not, so they cross as a canonical key (section 5.4).
    if native_type.map_value is not None:
        return f"Swift.Dictionary<{swift_key(native_type.set_key, external)}, {swift_type(native_type.map_value, call_only, callbacks, external, adapters=adapters)}>"

    if native_type.set_key is not None:
        return f"Swift.Set<{swift_key(native_type.set_key, external)}>"

    if native_type.array_element is not None:
        collection = "Array" if native_type.identity[0] == "list" else "ContiguousArray"
        return f"Swift.{collection}<{swift_type(native_type.array_element, call_only, callbacks, external, adapters=adapters)}>"

    if native_type.list_element is not None:
        return f"Swift.Array<{swift_type(native_type.list_element, call_only, callbacks, external, adapters=adapters)}>"

    if native_type.record_element is not None:
        return f"Swift.Array<{swift_type(native_type.record_element, call_only, callbacks, external, adapters=adapters)}>"

    if native_type.value_kind:
        return "Swift.String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Foundation.Data"

    if native_type.generic:
        return swift_instance_name(native_type)

    if native_type.record or native_type.nominal:
        return name

    return f"Swift.{SCALAR_NAMES[native_type.c_name]}"


# Swift exposes each concrete generic instance as its own struct, named from its definition and arguments such as PageUser, like C (section 4.9).
def swift_instance_name(native_type: NativeType) -> str:
    return native_type.generic + "".join(swift_argument_word(argument) for argument in native_type.generic_arguments)


def swift_argument_word(native_type: NativeType) -> str:
    if native_type.external:
        return native_type.external[-1]

    if native_type.generic:
        return swift_instance_name(native_type)

    if native_type.boolean:
        return "Bool"

    if native_type.temporal:
        return native_type.temporal.capitalize()

    if native_type.uuid:
        return "Uuid"

    if native_type.optional_payload is not None:
        return "Optional" + swift_argument_word(native_type.optional_payload)

    element = native_type.array_element or native_type.list_element or native_type.record_element

    if element is not None:
        return swift_argument_word(element) + "List"

    if native_type.value_kind:
        return "String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Data"

    if native_type.buffer:
        return "DataRef"

    if native_type.record or native_type.nominal or native_type.interface:
        return native_type.cpp_name

    return SCALAR_NAMES[native_type.c_name]


def swift_closure(invoke: NativeOperation, call_only: frozenset[str] = frozenset(), external: dict[tuple[str, ...], str] | None = None, callbacks: dict[str, NativeOperation] | None = None, adapters: Mapping[tuple[str, ...], ExternalTarget] | None = None) -> str:
    arguments = ", ".join(swift_type(argument.type, call_only, callbacks, external, adapters=adapters) for argument in invoke.arguments)
    result = "Swift.Void" if invoke.result.c_name == "void" else swift_type(invoke.result, call_only, callbacks, external, adapters=adapters)
    return f"({arguments}) throws -> {result}"


def swift_callbacks(*plans: NativePlan) -> dict[str, NativeOperation]:
    return {interface.c_name: interface.operations[0] for plan in plans for interface in plan.interfaces if interface.callback}


# The types that the callback closures of a module name, also through the callbacks those closures take.
def swift_closure_types(plan: NativePlan, callbacks: dict[str, NativeOperation]) -> list[NativeType]:
    pending = [item.interface for item in plan.named_types if item.callback]
    seen: set[str] = set()
    named: list[NativeType] = []

    while pending:
        name = pending.pop()

        if name in seen:
            continue

        seen.add(name)
        invoke = callbacks[name]

        for item in NativePlan.reached((invoke.result, *(argument.type for argument in invoke.arguments))):
            named.append(item)

            if item.callback:
                pending.append(item.interface)

    return named


def swift_key(native_type: NativeType, external: dict[tuple[str, ...], str] | None = None) -> str:
    return "PolyGlueTextKey" if native_type.value_kind else swift_type(native_type, external=external)


# A list with structured elements builds its native elements in an arena, so the views of every element stay valid without one nested scope per element. Every owned record that can be a list element gets an arena conversion in its own module, because a module that imports the record may put it in its own lists, and Swift modules share one package, so the importer calls the owner's conversion instead of declaring a second one. A record that holds a DataRef is never a list element, so it gets none.
def swift_arena_values(plan: NativePlan) -> list[NativeRecord | NativeType]:
    records = {record.type.c_name: record for record in plan.records}
    ordered: dict[str, NativeRecord | NativeType] = {}
    pending = [*plan.record_lists, *plan.keyed, *(record.type for record in plan.records if record.type.owned_name and not record.type.captures_buffers)]

    while pending:
        native_type = pending.pop()

        if native_type.c_name in ordered:
            continue

        # A set or map converts through the arena too, and a map value can need its own arena conversion.
        if native_type.set_key is not None:
            ordered[native_type.c_name] = native_type

            if native_type.map_value is not None:
                pending.append(native_type.map_value)
        elif native_type.record_element is not None:
            ordered[native_type.c_name] = native_type
            pending.append(native_type.record_element)
        elif native_type.optional_payload is not None and (native_type.owned_name or native_type.optional_payload.result_arguments):
            ordered[native_type.c_name] = native_type
            pending.append(native_type.optional_payload)
        elif native_type.result_arguments:
            ordered[native_type.c_name] = native_type
            pending.extend(argument for argument in native_type.result_arguments if argument.c_name != "void")
        elif native_type.record and native_type.owned_name and native_type.c_name in records:
            record = records[native_type.c_name]
            ordered[native_type.c_name] = record
            pending.extend(field.type for field in record.fields)

    return sorted(ordered.values(), key=lambda value: value.type.c_name if isinstance(value, NativeRecord) else value.c_name)


# Swift names constants in camelCase (section 7.2), while the shared plan carries the C++ names.
def swift_constant_names(plan: NativePlan, span: SourceSpan) -> dict[str, str]:
    return {constant.c_name: constant.cpp_name for constant in plan.constants}


def swift_variant_cases(plan: NativePlan) -> dict[tuple[str, str], str]:
    return {(record.type.c_name, case.c_name): case.cpp_name for record in plan.records if record.type.variant for case in record.fields}


# The interfaces that inherit an interface, deepest first, so a received reference becomes the most derived type its provider advertises.
def swift_descendants(plan: NativePlan) -> dict[str, list[NativeInterface]]:
    descendants: dict[str, list[NativeInterface]] = {}

    for interface in sorted(plan.interfaces, key=lambda item: (-len(item.ancestors), item.c_name)):
        for ancestor in interface.ancestors:
            descendants.setdefault(ancestor.c_name, []).append(interface)

    return descendants


# A class reaches the operations of the protocols it conforms to through its own methods, up to the nearest class it inherits.
def swift_inherited(interface: NativeInterface) -> list[tuple[NativeInterface, NativeOperation]]:
    inherited = []

    for ancestor in interface.ancestors:
        if not interface.implementable_in("swift") and not ancestor.implementable_in("swift"):
            break

        inherited.extend((ancestor, operation) for operation in ancestor.operations)

    return inherited
