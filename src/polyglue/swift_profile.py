from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

KEYWORDS = frozenset(
    [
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
RESERVED_TYPES = {
    "Any",
    "AnyObject",
    "Error",
    "Foundation",
    "MemoryLayout",
    "PolyGlueAsyncCancellation",
    "PolyGlueAsyncNotification",
    "PolyGlueArray",
    "PolyGlueList",
    "PolyGlueNativeABI",
    "PolyGlueProvider",
    "PolyGlueProviderStorage",
    "PolyGlueResult",
    "PolyGlueRuntimeError",
    "PolyGlueServiceObserver",
    "PolyGlueValue",
    "PolyGlueVoidResult",
    "Self",
    "ServiceRegistry",
    "Swift",
    "Unmanaged",
    "UnsafeMutablePointer",
    "UnsafeMutableRawPointer",
}
SCALAR_NAMES = {f"{prefix}{width}_t": f"{swift}{width}" for prefix, swift in (("int", "Int"), ("uint", "UInt")) for width in (8, 16, 32, 64)} | {"float": "Float", "double": "Double"}


def validate_swift(plan: NativePlan, span: SourceSpan) -> None:
    names = {record.type.cpp_name for record in plan.records} | {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums}

    if names & RESERVED_TYPES:
        name = min(names & RESERVED_TYPES)
        raise SemanticError("SWIFT_NAME_COLLISION", f"Swift type conflicts with the native support module: {name}", span)


def swift_identifier(name: str) -> str:
    return f"`{name}`" if name in KEYWORDS else name


def swift_throwing_types(plan: NativePlan) -> set[str]:
    throwing = {definition.type.c_name for definition in plan.enums} | {result.c_name for result in plan.results}
    throwing.update(value.c_name for value in plan.optionals)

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

    if native_type.array_element is not None:
        collection = "Array" if native_type.identity[0] == "list" else "ContiguousArray"
        return f"Swift.{collection}<{swift_type(native_type.array_element)}>"

    if native_type.list_element is not None:
        return f"Swift.Array<{swift_type(native_type.list_element)}>"

    if native_type.value_kind:
        return "Swift.String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Foundation.Data"

    if native_type.record or native_type.nominal:
        return native_type.cpp_name

    return f"Swift.{SCALAR_NAMES[native_type.c_name]}"


# Swift calls a call-only interface through a final class, so only that class can own static operations, and a Swift implementation exchanges only plain values.
def validate_swift_interfaces(plan: NativePlan, span: SourceSpan) -> None:
    for interface in plan.interfaces:
        values = any(item.interface for operation in interface.operations for item in (operation.result, *(argument.type for argument in operation.arguments)))

        if interface.implementable_in("swift") and interface.statics:
            raise SemanticError("NATIVE_UNSUPPORTED", f"Swift calls static operations only on an interface it cannot implement. Remove +swift from {interface.cpp_name} or move the static operations", span)

        if interface.implementable_in("swift") and values:
            raise SemanticError("NATIVE_UNSUPPORTED", f"A Swift implementation of {interface.cpp_name} cannot take or return interface references yet. Mark the interface +cpp to call it from Swift", span)

        if not interface.implementable_in("swift") and interface.has_async:
            raise SemanticError("NATIVE_UNSUPPORTED", f"Swift cannot call async operations of the call-only interface {interface.cpp_name} yet", span)
