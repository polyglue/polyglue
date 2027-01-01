import re
from dataclasses import dataclass

from polyglue.annotation_validation import annotation_string
from polyglue.naming_policy import NamingPolicy
from polyglue.native_names import CONSTANT_MACROS, lower_names, valid_cpp_identifier
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata

# The annotation namespaces that name a target's declarations. JavaScript and TypeScript share the WebAssembly bindings, so both namespaces name them.
NAME_NAMESPACES = {"c": ("c",), "cpp": ("cpp",), "swift": ("swift",), "objc": ("objc",), "java": ("java",), "kotlin": ("kotlin",), "dart": ("dart",), "wasm": ("javascript", "typescript"), "python": ("python",), "csharp": ("csharp",)}

# The annotations each target renders beyond its names. The native functions of every target carry the C name, so @c.name always applies.
TARGET_ANNOTATIONS = {
    "swift": frozenset({("swift", "label"), ("swift", "nothrow"), ("platform", "apple"), ("swift", "implementation")}),
    "objc": frozenset({("objc", "selector"), ("platform", "apple"), ("objc", "implementation")}),
    "kotlin": frozenset({("kotlin", "implementation")}),
    "java": frozenset({("java", "implementation")}),
    "csharp": frozenset({("csharp", "implementation")}),
    "python": frozenset({("python", "implementation")}),
    "dart": frozenset({("dart", "implementation")}),
    "wasm": frozenset({("javascript", "implementation")}),
}

# A target name outside C and C++ is a plain identifier. Each target escapes or rejects its own keywords.
IDENTIFIER = re.compile(r"[A-Za-z][A-Za-z0-9_]*")

# A Swift callable name is a base name with an optional list of argument labels, where `_` omits a label.
SWIFT_CALLABLE = re.compile(r"([A-Za-z][A-Za-z0-9]*)(?:\(((?:(?:[A-Za-z][A-Za-z0-9]*|_):)*)\))?")
SWIFT_LABEL = re.compile(r"[A-Za-z][A-Za-z0-9]*|_")


# Each target takes its own name annotation for every public declaration. The C++ names and the C++ naming policy are the default public names of the managed targets, so @cpp.name and the C++ policy apply only to the C++ target.
@dataclass(frozen=True, slots=True)
class NativeNaming:
    policy: NamingPolicy
    target: str

    def names(self, metadata: SyntaxMetadata, name: str, span: SourceSpan, category: str | None, *, type_name: bool = False, c_prefixed: bool = False) -> tuple[str, str]:
        explicit_c = explicit_name(metadata, "c")
        explicit_public = self.explicit_public(metadata, category)
        c_name = explicit_c or ""
        public_name = explicit_public or ""

        if explicit_c is None or (explicit_public is None and category is None):
            default_c, default_public = lower_names(name, span, type_name=type_name, c_prefixed=c_prefixed)
            c_name = explicit_c or default_c
            public_name = explicit_public or default_public

        if explicit_public is None and category is not None:
            public_name = self.public(category, name, span)

        if category == "constants" and self.target == "cpp" and public_name in CONSTANT_MACROS:
            raise SemanticError("NATIVE_NAME", f"{public_name} is a macro of the C library, so it cannot name a C++ constant. Rename it with @cpp.name", span)

        return c_name, public_name

    def public(self, category: str, name: str, span: SourceSpan) -> str:
        public = self.policy.apply(category, name)

        if not valid_identifier(public, self.target):
            raise SemanticError("NATIVE_NAME", f"Name cannot be emitted as a public {self.target} identifier: {public}", span)

        return public

    def explicit_public(self, metadata: SyntaxMetadata, category: str | None) -> str | None:
        if self.target == "swift" and category in {"methods", "async_methods"}:
            callable_name = swift_callable(metadata)
            return None if callable_name is None else callable_name[0]

        if self.target == "swift" and category == "parameters":
            return swift_label(metadata) or target_name(metadata, "swift")

        return target_name(metadata, self.target)


# The annotations a target renders: its names, @c.name, which names the native functions of every target, @deprecated and its own target annotations.
def handled_annotations(target: str) -> frozenset[tuple[str, ...]]:
    names = {(namespace, "name") for namespace in ("c", *NAME_NAMESPACES.get(target, ()))}
    return frozenset(names) | {("deprecated",)} | TARGET_ANNOTATIONS.get(target, frozenset())


def explicit_name(metadata: SyntaxMetadata, namespace: str) -> str | None:
    for annotation in metadata.annotations:
        if annotation.name == (namespace, "name"):
            value = annotation_string(annotation)

            if not valid_identifier(value, namespace):
                raise SemanticError("NATIVE_NAME", f"@{namespace}.name must be a valid identifier: {value}", annotation.span)

            return value

    return None


# A target's own name, from the first of its namespaces that names the declaration. JavaScript and TypeScript names must agree, because both describe one export.
def target_name(metadata: SyntaxMetadata, target: str) -> str | None:
    names = {namespace: value for namespace in NAME_NAMESPACES.get(target, ()) if (value := explicit_name(metadata, namespace)) is not None}

    if len(set(names.values())) > 1:
        span = next(annotation.span for annotation in metadata.annotations if annotation.name[-1] == "name" and annotation.name[0] in names)
        raise SemanticError("NATIVE_NAME", f"@javascript.name and @typescript.name disagree: {names['javascript']} and {names['typescript']}", span)

    return next(iter(names.values()), None)


def valid_identifier(name: str, target: str) -> bool:
    return valid_cpp_identifier(name) if target in {"c", "cpp"} else IDENTIFIER.fullmatch(name) is not None


def name_namespace(target: str) -> str:
    return NAME_NAMESPACES.get(target, (target,))[0]


# The base name and argument labels of a @swift.name on an operation. A plain name keeps the default labels.
def swift_callable(metadata: SyntaxMetadata) -> tuple[str, tuple[str, ...] | None] | None:
    for annotation in metadata.annotations:
        if annotation.name == ("swift", "name"):
            value = annotation_string(annotation)
            match = SWIFT_CALLABLE.fullmatch(value)

            if match is None:
                raise SemanticError("SWIFT_NAME", f"@swift.name must be a Swift name such as index(of:in:): {value}", annotation.span)

            labels = match.group(2)
            return match.group(1), None if labels is None else tuple(label for label in labels.split(":") if label)

    return None


def swift_label(metadata: SyntaxMetadata) -> str | None:
    for annotation in metadata.annotations:
        if annotation.name == ("swift", "label"):
            value = annotation_string(annotation)

            if SWIFT_LABEL.fullmatch(value) is None:
                raise SemanticError("SWIFT_NAME", f"@swift.label must be a Swift argument label or _: {value}", annotation.span)

            return value

    return None
