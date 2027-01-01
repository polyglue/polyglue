import re

from polyglue.annotation_catalog import IMPLEMENTATION_NAMESPACES
from polyglue.annotation_validation import annotation_string
from polyglue.csharp_names import KEYWORDS as CSHARP_KEYWORDS
from polyglue.dart_names import BUILT_IN_WORDS, RESERVED_WORDS
from polyglue.interface_body import InterfaceBody
from polyglue.java_profile import JAVA_KEYWORDS
from polyglue.kotlin_profile import HARD_KEYWORDS
from polyglue.language_names import JAVA_PACKAGE_WORDS, SWIFT_MODULE_WORDS
from polyglue.native_names import KEYWORDS as NATIVE_KEYWORDS
from polyglue.semantic_error import SemanticError
from polyglue.swift_names import KEYWORDS as SWIFT_KEYWORDS
from polyglue.syntax_metadata import SyntaxMetadata

LANGUAGE_NAMES = {"kotlin": "Kotlin", "java": "Java", "swift": "Swift", "objc": "Objective-C", "dart": "Dart", "javascript": "JavaScript", "python": "Python", "csharp": "C#"}

SEGMENT = r"[A-Za-z][A-Za-z0-9_]*"
CLASS_NAMES = {
    "kotlin": re.compile(rf"{SEGMENT}(\.{SEGMENT})*"),
    "java": re.compile(rf"{SEGMENT}(\.{SEGMENT})*"),
    "swift": re.compile(rf"{SEGMENT}(\.{SEGMENT})?"),
    "objc": re.compile(SEGMENT),
    "dart": re.compile(SEGMENT),
    "javascript": re.compile(SEGMENT),
    "python": re.compile(rf"{SEGMENT}(\.{SEGMENT})+"),
    "csharp": re.compile(rf"{SEGMENT}(\.{SEGMENT})*"),
}
CLASS_FORMS = {
    "kotlin": "a class name such as com.example.app.TokenStore",
    "java": "a class name such as com.example.app.TokenStore",
    "swift": "a type name such as TokenStore or App.TokenStore",
    "objc": "a class name such as APPTokenStore",
    "dart": "a class name such as TokenStore",
    "javascript": "a class name such as TokenStore",
    "python": "a module path and class such as app.services.TokenStore",
    "csharp": "a type name such as Example.App.TokenStore",
}

# The words that cannot be a part of a class name the generated code writes. Python and JavaScript look the class up by its text.
RESERVED_PARTS = {"kotlin": HARD_KEYWORDS, "java": JAVA_KEYWORDS - JAVA_PACKAGE_WORDS, "swift": SWIFT_KEYWORDS - SWIFT_MODULE_WORDS, "objc": NATIVE_KEYWORDS, "dart": RESERVED_WORDS | BUILT_IN_WORDS, "csharp": CSHARP_KEYWORDS}

# Each pair shares one host, which can create only one implementation of an interface.
SHARED_HOSTS = (("swift", "objc"), ("kotlin", "java"))


# An implementation named in the IDL is created by the generated code of its language, so the name must fit that language and the language must be allowed to implement the interface.
def check_named_implementations(name: str, body: InterfaceBody, metadata: SyntaxMetadata) -> None:
    named = {annotation.name[0]: annotation for annotation in metadata.annotations if annotation.name[1:] == ("implementation",)}
    markers = [marker.language for marker in body.implementations]

    for namespace, annotation in named.items():
        label = f"@{namespace}.implementation"
        value = annotation_string(annotation)
        language = LANGUAGE_NAMES[namespace]
        marker = IMPLEMENTATION_NAMESPACES[namespace]

        # A base always declares instance operations, which the derived interface inherits.
        if body.base is None and all(method.static for method in body.methods):
            raise SemanticError("ANNOTATION_PLACEMENT", f"{label} is not allowed on {name}, which has no instance operations and so no implementation", annotation.span)

        if not CLASS_NAMES[namespace].fullmatch(value) or reserved_name(namespace, value):
            raise SemanticError("ANNOTATION_ARGUMENTS", f"{label} expects {CLASS_FORMS[namespace]}, not {value}", annotation.arguments[0].span)

        if markers and marker not in markers:
            raise SemanticError("IMPLEMENTATION_LANGUAGE", f"{name} is marked {' '.join('+' + item for item in markers)}, so {language} cannot implement it. Add +{marker} or remove {label}", annotation.span)

    for first, second in SHARED_HOSTS:
        if first in named and second in named:
            raise SemanticError("IMPLEMENTATION_CONFLICT", f"{name} names implementations in {LANGUAGE_NAMES[first]} and {LANGUAGE_NAMES[second]}, which share one host. Keep one of them", named[second].span, (named[first].span,))


# Java accepts words such as record in a package, and never as the name of a class.
def reserved_name(namespace: str, value: str) -> bool:
    parts = value.split(".")
    return not RESERVED_PARTS.get(namespace, frozenset()).isdisjoint(parts) or (namespace == "java" and parts[-1] in JAVA_KEYWORDS)
