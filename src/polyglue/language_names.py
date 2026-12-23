import re

from polyglue.dart_names import RESERVED_WORDS
from polyglue.java_profile import JAVA_KEYWORDS
from polyglue.native_names import valid_clang_module
from polyglue.swift_profile import KEYWORDS as SWIFT_KEYWORDS

PACKAGE_NAME = re.compile(r"[A-Za-z_][A-Za-z_0-9]*(?:\.[A-Za-z_][A-Za-z_0-9]*)*")
DART_PACKAGE = re.compile(r"[a-z][a-z0-9_]*")

# Words with a meaning only in some positions, which each language still accepts as the name of a package or a module.
JAVA_PACKAGE_WORDS = frozenset({"permits", "record", "sealed", "var", "yield"})
# The words pub refuses as a package name besides the reserved words of Dart.
DART_PACKAGE_WORDS = frozenset({"abstract", "as", "covariant", "deferred", "export", "external", "hide", "implements", "import", "interface", "late", "library", "mixin", "of", "on", "operator", "part", "required", "sealed", "set", "type"})
SWIFT_MODULE_WORDS = frozenset({"actor", "await", "borrowing", "consuming", "isolated", "nonisolated", "open", "package"})


# Kotlin escapes keywords, and only the java and kotlin packages themselves are closed to an app.
def valid_kotlin_package(package: str) -> bool:
    return PACKAGE_NAME.fullmatch(package) is not None and package.split(".", 1)[0] not in {"java", "kotlin"}


def valid_java_package(package: str) -> bool:
    return valid_kotlin_package(package) and not set(package.split(".")) & (JAVA_KEYWORDS - JAVA_PACKAGE_WORDS)


def valid_dart_package(package: str) -> bool:
    return DART_PACKAGE.fullmatch(package) is not None and package not in RESERVED_WORDS | DART_PACKAGE_WORDS


def valid_swift_module(module: str) -> bool:
    return valid_clang_module(module) and module != "Swift" and module not in SWIFT_KEYWORDS - SWIFT_MODULE_WORDS
