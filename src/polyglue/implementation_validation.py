import re

from polyglue.annotation_catalog import IMPLEMENTATION_NAMESPACES
from polyglue.annotation_validation import annotation_string
from polyglue.interface_body import InterfaceBody
from polyglue.java_profile import JAVA_KEYWORDS
from polyglue.semantic_error import SemanticError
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

# Each pair shares one host, which can create only one implementation of an interface.
SHARED_HOSTS = (("swift", "objc"), ("kotlin", "java"))

# C# and Python do not implement async operations yet, so neither can create an implementation of an interface that has them.
SYNC_ONLY = ("csharp", "python")


# An implementation named in the IDL is created by the generated code of its language, so the name must fit that language and the language must be allowed to implement the interface.
def check_named_implementations(name: str, body: InterfaceBody, metadata: SyntaxMetadata) -> None:
    named = {annotation.name[0]: annotation for annotation in metadata.annotations if annotation.name[1:] == ("implementation",)}
    markers = [marker.language for marker in body.implementations]

    for namespace, annotation in named.items():
        label = f"@{namespace}.implementation"
        value = annotation_string(annotation)
        language = LANGUAGE_NAMES[namespace]
        marker = IMPLEMENTATION_NAMESPACES[namespace]

        if body.methods and all(method.static for method in body.methods):
            raise SemanticError("ANNOTATION_PLACEMENT", f"{label} is not allowed on {name}, which has only static operations and so no implementation", annotation.span)

        if not CLASS_NAMES[namespace].fullmatch(value) or (namespace in ("kotlin", "java") and JAVA_KEYWORDS & set(value.split("."))):
            raise SemanticError("ANNOTATION_ARGUMENTS", f"{label} expects {CLASS_FORMS[namespace]}, not {value}", annotation.arguments[0].span)

        if markers and marker not in markers:
            raise SemanticError("IMPLEMENTATION_LANGUAGE", f"{name} is marked {' '.join('+' + item for item in markers)}, so {language} cannot implement it. Add +{marker} or remove {label}", annotation.span)

        if namespace in SYNC_ONLY and any(method.asynchronous for method in body.methods):
            raise SemanticError("NATIVE_UNSUPPORTED", f"{language} implementations of interfaces with async operations are not implemented yet, so {label} cannot name one for {name}", annotation.span)

    for first, second in SHARED_HOSTS:
        if first in named and second in named:
            raise SemanticError("IMPLEMENTATION_CONFLICT", f"{name} names implementations in {LANGUAGE_NAMES[first]} and {LANGUAGE_NAMES[second]}, which share one host. Keep one of them", named[second].span, (named[first].span,))
