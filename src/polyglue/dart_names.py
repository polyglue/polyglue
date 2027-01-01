import re
from collections.abc import Callable, Iterable

from polyglue.dart_type_names import SHARED_TYPES, DartTypeNames
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The types no module can declare: the lowercase types of Dart, its function type and the two entry points every package exports.
RESERVED_TYPES = {"Function", "PolyGlue", "ServiceRegistry", "bool", "double", "int", "override"}
# The words Dart never accepts as a name.
RESERVED_WORDS = {"assert", "await", "break", "case", "catch", "class", "const", "continue", "default", "do", "else", "enum", "extends", "false", "final", "finally", "for", "if", "in", "is", "new", "null", "rethrow", "return", "super", "switch", "this", "throw", "true", "try", "var", "void", "while", "with", "yield"}
# The words Dart accepts as the name of a member or a parameter, but not as the name of a type.
BUILT_IN_WORDS = {"abstract", "as", "covariant", "deferred", "dynamic", "export", "extension", "external", "factory", "get", "implements", "import", "interface", "late", "library", "mixin", "operator", "part", "required", "set", "static", "typedef"}
OBJECT_MEMBERS = {"hashCode", "noSuchMethod", "runtimeType", "toString"}


# Rejects the names of a module that Dart or the generated code already uses, each with its place and the way to rename it.
class DartNames:
    def __init__(self, place: Callable[[str], SourceSpan]) -> None:
        self.place = place

    def reject(self, message: str, name: str) -> SemanticError:
        return SemanticError("DART_NAME_COLLISION", f"{DartTypeNames.public(message)}. Rename it with @dart.name", self.place(name))

    # A type can share its name with one of Dart or of the support, and a case of a variant cannot, because Dart code names both without a prefix. Each case comes with its name in the IDL.
    def types(self, names: list[str], cases: list[tuple[str, str]]) -> None:
        places = {DartTypeNames.public(name): name for name in names} | dict(cases)
        classes = [name for name, _ in cases]
        public = {DartTypeNames.public(name) for name in names}
        taken = sorted((public | set(classes)) & (RESERVED_TYPES | RESERVED_WORDS | BUILT_IN_WORDS) | set(classes) & SHARED_TYPES)

        if taken:
            raise self.reject(f"Dart bindings reserve the type name: {taken[0]}", places[taken[0]])

        clashing = sorted(name for name in classes if classes.count(name) > 1 or name in public)

        if clashing:
            raise self.reject(f"The Dart variant case class collides with another name: {clashing[0]}", places[clashing[0]])

        # Generated code names the codec and the proxy of a type after it.
        derived = sorted(name for name in places for other in names if name in {DartTypeNames.public(DartTypeNames.codec(other)), DartTypeNames.proxy(other)})

        if derived:
            raise self.reject(f"The Dart type has the name of a generated class of another type: {derived[0]}", places[derived[0]])

    # A member hides every type of the same name inside its class, so it cannot share the name of its class or of a type the class names.
    def members(self, owner: str, names: Iterable[str], types: Iterable[str], reserved: set[str]) -> None:
        hidden = {word for written in types for word in re.findall(r"\w+", written)}
        taken = RESERVED_TYPES | SHARED_TYPES | RESERVED_WORDS | OBJECT_MEMBERS | {DartTypeNames.public(name) for name in (*hidden, owner)} | reserved

        for name in names:
            if name in taken:
                raise self.reject(f"Dart bindings reserve the member name: {name} of {owner}", f"{owner}.{name}")

    def parameters(self, owner: str, names: Iterable[str]) -> None:
        for name in names:
            if name in RESERVED_WORDS:
                raise self.reject(f"Dart reserves the parameter name: {name} of {owner}", owner)

    # The package exports its constants beside the names of its service slots.
    def constants(self, names: list[str], services: set[str]) -> None:
        taken = sorted(set(names) & (RESERVED_WORDS | BUILT_IN_WORDS | services))

        if taken:
            raise self.reject(f"Dart reserves the constant name: {taken[0]}", taken[0])
