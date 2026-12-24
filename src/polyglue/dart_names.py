import re
from collections.abc import Iterable

from polyglue.dart_type_names import MARK, SHARED_TYPES, DartTypeNames
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The types no module can declare: the lowercase types of Dart, its function type and the two entry points every package exports.
RESERVED_TYPES = {"Function", "PolyGlue", "ServiceRegistry", "bool", "double", "int", "override"}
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
        return SemanticError("DART_NAME_COLLISION", f"{DartTypeNames.public(message)}. Rename it with @dart.name", self.span)

    # A type that shares its name with a Dart or support type arrives marked, so only a variant case still collides with one.
    def types(self, names: set[str], reserved: set[str]) -> None:
        taken = sorted(names & (RESERVED_TYPES | SHARED_TYPES | RESERVED_WORDS | BUILT_IN_WORDS | reserved))

        if taken:
            raise self.reject(f"Dart bindings reserve the type name: {taken[0]}")

        private = sorted(name for name in names if name.startswith("polyglue") and not name.startswith(MARK))

        if private:
            raise self.reject(f"Dart bindings reserve the names that start with polyglue: {private[0]}")

    # A member hides every type of the same name inside its class, so it cannot share the name of its class or of a type the class names.
    def members(self, owner: str, names: Iterable[str], types: Iterable[str], reserved: set[str]) -> None:
        hidden = {word for written in types for word in re.findall(r"\w+", written)}
        taken = RESERVED_TYPES | SHARED_TYPES | RESERVED_WORDS | OBJECT_MEMBERS | CONVERSIONS | {DartTypeNames.public(name) for name in (*hidden, owner)} | reserved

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
