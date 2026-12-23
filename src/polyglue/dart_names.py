import re
from collections.abc import Iterable

from polyglue.native_defaults import DART_ARRAY_TYPES
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The types generated code names, which a type of a module would hide or make ambiguous.
RESERVED_TYPES = {
    "ArgumentError",
    "BigInt",
    "CancellationSource",
    "CancellationToken",
    "DartAsyncCalls",
    "DartAsyncJobs",
    "DartAttachment",
    "DartBridge",
    "DartByteValues",
    "DartDispatch",
    "DartStart",
    "DartStreamProducers",
    "DartStreams",
    "Deprecated",
    "DynamicLibrary",
    "Function",
    "Future",
    "List",
    "Map",
    "MapEntry",
    "Native",
    "NativeReference",
    "Object",
    "Pointer",
    "PolyGlue",
    "PolyGlueBinding",
    "PolyGlueData",
    "PolyGlueDate",
    "PolyGlueDuration",
    "PolyGlueError",
    "PolyGlueErrorDetails",
    "PolyGlueExchange",
    "PolyGlueInherited",
    "PolyGlueStatus",
    "PolyGlueTimestamp",
    "PolyGlueUuid",
    "PolyGlueWeakOpen",
    "PolyGlueWeakRef",
    "ProviderOwner",
    "RecordListCodec",
    "Result",
    "ServiceRegistry",
    "Set",
    "Stream",
    "String",
    "Type",
    "Uint64",
    "VoidResult",
    "bool",
    "double",
    "int",
    "override",
} | {name for name in DART_ARRAY_TYPES.values() if name.endswith("List")}
# The words Dart never accepts as a name.
RESERVED_WORDS = {"assert", "await", "break", "case", "catch", "class", "const", "continue", "default", "do", "else", "enum", "extends", "false", "final", "finally", "for", "if", "in", "is", "new", "null", "rethrow", "return", "super", "switch", "this", "throw", "true", "try", "var", "void", "while", "with", "yield"}
# The words Dart accepts as the name of a member or a parameter, but not as the name of a type.
BUILT_IN_WORDS = {"abstract", "as", "covariant", "deferred", "dynamic", "export", "extension", "external", "factory", "get", "implements", "import", "interface", "late", "library", "mixin", "operator", "part", "required", "set", "static", "typedef"}
OBJECT_MEMBERS = {"hashCode", "noSuchMethod", "runtimeType", "toString"}
ENUM_MEMBERS = {"index", "values", "rawValue", "fromRawValue"}
FLAGS_MEMBERS = {"bits", "fromBits"}
# The conversion functions a generated class calls, which a member of the same name would hide inside it.
CONVERSIONS = {"checkedBigInt", "checkedFloat32", "checkedInt", "convertExternal", "decodeBigInt", "decodeBool", "decodeFloat", "decodeInt", "distinctMap", "distinctSet", "encodeFloat", "floatHash", "resultValueHash", "sameBytes", "sameFloat", "sameResultValue", "snapshotResultValue"}


# Rejects the names of a module that Dart or the generated code already uses, each with the way to rename it.
class DartNames:
    def __init__(self, span: SourceSpan) -> None:
        self.span = span

    def reject(self, message: str) -> SemanticError:
        return SemanticError("DART_NAME_COLLISION", f"{message}. Rename it with @dart.name", self.span)

    def types(self, names: Iterable[str], reserved: set[str]) -> None:
        taken = sorted(set(names) & (RESERVED_TYPES | RESERVED_WORDS | BUILT_IN_WORDS | reserved))

        if taken:
            raise self.reject(f"Dart bindings reserve the type name: {taken[0]}")

    # A member hides every type of the same name inside its class, so it cannot share the name of its class or of a type the class names.
    def members(self, owner: str, names: Iterable[str], types: Iterable[str], reserved: set[str]) -> None:
        hidden = {word for written in types for word in re.findall(r"\w+", written)}
        taken = RESERVED_TYPES | RESERVED_WORDS | OBJECT_MEMBERS | CONVERSIONS | hidden | reserved | {owner}

        for name in names:
            if name in taken:
                raise self.reject(f"Dart bindings reserve the member name: {name} of {owner}")

            if name.startswith("polyglue"):
                raise self.reject(f"Dart bindings reserve the names that start with polyglue: {name} of {owner}")

    def parameters(self, owner: str, names: Iterable[str]) -> None:
        for name in names:
            if name in RESERVED_WORDS:
                raise self.reject(f"Dart reserves the parameter name: {name} of {owner}")

    def constants(self, names: Iterable[str]) -> None:
        taken = sorted(set(names) & (RESERVED_WORDS | BUILT_IN_WORDS))

        if taken:
            raise self.reject(f"Dart reserves the constant name: {taken[0]}")
