from polyglue.name_words import NAME_WORDS
from polyglue.native_names import lower_names
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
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

# Only the public support API and the modules the generated code names collide with a user type. The helpers only generated code uses live in the PolyGlueSupport namespace, and standard library types are written as Swift.X.
RESERVED_TYPES = {"Any", "Foundation", "PolyGlueDate", "PolyGlueDuration", "PolyGlueNativeABI", "PolyGlueResult", "PolyGlueRuntimeError", "PolyGlueStatus", "PolyGlueSupport", "PolyGlueTextKey", "PolyGlueTimestamp", "PolyGlueVoidResult", "Self", "ServiceRegistry", "Swift"}
TEMPORAL_NAMES = {"date": "PolyGlueDate", "timestamp": "PolyGlueTimestamp", "duration": "PolyGlueDuration"}
SCALAR_NAMES = {f"{prefix}{width}_t": f"{swift}{width}" for prefix, swift in (("int", "Int"), ("uint", "UInt")) for width in (8, 16, 32, 64)} | {"float": "Float", "double": "Double"}


def validate_swift(plan: NativePlan, span: SourceSpan) -> None:
    names = {record.type.cpp_name for record in plan.records} | {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums}

    if names & RESERVED_TYPES:
        name = min(names & RESERVED_TYPES)
        raise SemanticError("SWIFT_NAME_COLLISION", f"Swift type conflicts with the native support module: {name}", span)


def swift_identifier(name: str) -> str:
    return f"`{name}`" if name in KEYWORDS else name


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


def swift_type(native_type: NativeType, call_only: frozenset[str] = frozenset()) -> str:
    if native_type.optional_payload is not None:
        payload = swift_type(native_type.optional_payload, call_only)
        return f"({payload})?" if " " in payload else f"{payload}?"

    # A call-only interface is a final class, and an implementable one is a protocol whose implementations must be Sendable to cross languages.
    if native_type.interface:
        return native_type.cpp_name if native_type.cpp_name in call_only else f"any {native_type.cpp_name} & Swift.Sendable"

    if native_type.result_arguments:
        success, failure = native_type.result_arguments
        error = swift_type(failure)

        if failure.nominal == "enum":
            value = "Swift.Void" if success.c_name == "void" else swift_type(success)
            return f"Swift.Result<{value}, {error}>"

        if success.c_name == "void":
            return f"PolyGlueVoidResult<{error}>"

        return f"PolyGlueResult<{swift_type(success)}, {error}>"

    if native_type.boolean:
        return "Swift.Bool"

    if native_type.temporal:
        return TEMPORAL_NAMES[native_type.temporal]

    # Text keys compare by their exact scalars, which a Swift String does not, so they cross as a canonical key (section 5.4).
    if native_type.map_value is not None:
        return f"Swift.Dictionary<{swift_key(native_type.set_key)}, {swift_type(native_type.map_value, call_only)}>"

    if native_type.set_key is not None:
        return f"Swift.Set<{swift_key(native_type.set_key)}>"

    if native_type.array_element is not None:
        collection = "Array" if native_type.identity[0] == "list" else "ContiguousArray"
        return f"Swift.{collection}<{swift_type(native_type.array_element)}>"

    if native_type.list_element is not None:
        return f"Swift.Array<{swift_type(native_type.list_element)}>"

    if native_type.record_element is not None:
        return f"Swift.Array<{swift_type(native_type.record_element, call_only)}>"

    if native_type.value_kind:
        return "Swift.String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Foundation.Data"

    if native_type.record or native_type.nominal:
        return native_type.cpp_name

    return f"Swift.{SCALAR_NAMES[native_type.c_name]}"


def swift_key(native_type: NativeType) -> str:
    return "PolyGlueTextKey" if native_type.value_kind else swift_type(native_type)


# A list with structured elements builds its native elements in an arena, so the views of every element stay valid without one nested scope per element. Only the lists, owned records and optionals reachable from such an element need an arena conversion.
def swift_arena_values(plan: NativePlan) -> list[NativeRecord | NativeType]:
    records = {record.type.c_name: record for record in plan.records}
    ordered: dict[str, NativeRecord | NativeType] = {}
    pending = [*plan.record_lists, *plan.keyed]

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
        elif native_type.optional_payload is not None and native_type.owned_name:
            ordered[native_type.c_name] = native_type
            pending.append(native_type.optional_payload)
        elif native_type.record and native_type.owned_name:
            record = records[native_type.c_name]
            ordered[native_type.c_name] = record
            pending.extend(field.type for field in record.fields)

    return sorted(ordered.values(), key=lambda value: value.type.c_name if isinstance(value, NativeRecord) else value.c_name)


# Swift names constants in camelCase (section 7.2), while the shared plan carries the C++ names.
def swift_constant_names(plan: NativePlan, span: SourceSpan) -> dict[str, str]:
    return {constant.c_name: lower_names(constant.logical_name, span)[1] for constant in plan.constants}


# Swift names enum cases, flags members and variant cases in camelCase (section 7.2).
def swift_member_names(plan: NativePlan) -> dict[tuple[str, int], str]:
    return {(definition.type.c_name, member.value): NAME_WORDS.resolve(member.logical_name, "camelCase") for definition in plan.enums for member in definition.members}


def swift_variant_cases(plan: NativePlan) -> dict[tuple[str, str], str]:
    return {(record.type.c_name, case.c_name): NAME_WORDS.resolve(case.logical_name, "camelCase") for record in plan.records if record.type.variant for case in record.fields}
