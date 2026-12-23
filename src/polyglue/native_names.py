import re

from polyglue.name_words import NAME_WORDS
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The object-like macros and the function-like assert that the C standard library defines in lowercase. A name in a header fails wherever an application includes their headers first, so they are reserved like the keywords.
LIBRARY_MACROS = frozenset(["assert", "errno", "stderr", "stdin", "stdout"])

KEYWORDS = LIBRARY_MACROS | frozenset(
    [
        "alignas",
        "alignof",
        "and",
        "and_eq",
        "asm",
        "auto",
        "bitand",
        "bitor",
        "bool",
        "break",
        "case",
        "catch",
        "char",
        "char8_t",
        "char16_t",
        "char32_t",
        "char32_t",
        "class",
        "compl",
        "concept",
        "const",
        "const_cast",
        "consteval",
        "constexpr",
        "constinit",
        "continue",
        "co_await",
        "co_return",
        "co_yield",
        "decltype",
        "default",
        "delete",
        "do",
        "double",
        "dynamic_cast",
        "else",
        "enum",
        "explicit",
        "export",
        "extern",
        "false",
        "float",
        "for",
        "friend",
        "goto",
        "if",
        "inline",
        "int",
        "long",
        "mutable",
        "namespace",
        "new",
        "noexcept",
        "not",
        "not_eq",
        "nullptr",
        "operator",
        "or",
        "or_eq",
        "private",
        "protected",
        "public",
        "register",
        "reinterpret_cast",
        "requires",
        "restrict",
        "return",
        "short",
        "signed",
        "sizeof",
        "static",
        "static_assert",
        "static_cast",
        "struct",
        "switch",
        "template",
        "this",
        "thread_local",
        "throw",
        "true",
        "try",
        "typedef",
        "typeid",
        "typename",
        "union",
        "unsigned",
        "using",
        "virtual",
        "void",
        "volatile",
        "wchar_t",
        "while",
        "xor",
        "xor_eq",
    ]
)

NAMESPACE_SEGMENT = re.compile(r"[A-Za-z][A-Za-z0-9_]*")
CPP_IDENTIFIER = re.compile(r"[A-Za-z][A-Za-z0-9_]*")
CLANG_MODULE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")


# The support library owns every C name that starts with polyglue_ or POLYGLUE_, so a generated prefix never takes that namespace.
def reserved_c_prefix(prefix: str) -> bool:
    return prefix == "polyglue" or prefix.startswith("polyglue_")


# Generated files are named after their module in kebab-case, such as shop-cart.h for the module shop.cart.
def module_file_stem(module: tuple[str, ...]) -> str:
    return "-".join(module).replace("_", "-")


# A bundle folder is an include path, so a header named like a C standard header, or like a POSIX or Apple SDK header that the C library includes, would replace it. File systems on Apple platforms and Windows ignore case, so Availability.h on Apple platforms counts as availability.h.
STANDARD_HEADERS = frozenset(
    [
        "assert",
        "availability",
        "complex",
        "ctype",
        "errno",
        "fenv",
        "float",
        "inttypes",
        "iso646",
        "limits",
        "locale",
        "math",
        "pthread",
        "sched",
        "setjmp",
        "signal",
        "stdalign",
        "stdarg",
        "stdatomic",
        "stdbit",
        "stdbool",
        "stdckdint",
        "stddef",
        "stdint",
        "stdio",
        "stdlib",
        "stdnoreturn",
        "string",
        "tgmath",
        "threads",
        "time",
        "uchar",
        "unistd",
        "wchar",
        "wctype",
    ]
)


def hides_standard_header(header: str) -> bool:
    return not header.startswith("include/") and header.rsplit("/", 1)[-1].casefold() in STANDARD_HEADERS


def valid_cpp_namespace(name: str) -> bool:
    parts = name.split("::")
    return parts[0] not in {"std", "polyglue"} and all(NAMESPACE_SEGMENT.fullmatch(part) and "__" not in part and part not in KEYWORDS for part in parts)


def valid_cpp_identifier(name: str) -> bool:
    return CPP_IDENTIFIER.fullmatch(name) is not None and "__" not in name and name not in KEYWORDS


def valid_clang_module(name: str) -> bool:
    return CLANG_MODULE.fullmatch(name) is not None and name not in KEYWORDS


def lower_names(name: str, span: SourceSpan, *, type_name: bool = False, c_prefixed: bool = False) -> tuple[str, str]:
    identifier = NAME_WORDS.resolve(name, "snake_case")
    cpp_name = NAME_WORDS.resolve(name, "PascalCase" if type_name else "camelCase")

    if not identifier or not identifier[0].isalpha() or (not c_prefixed and identifier in KEYWORDS) or cpp_name in KEYWORDS:
        raise SemanticError("NATIVE_NAME", f"Name cannot be emitted as a native identifier: {name}", span)

    return identifier, cpp_name


def camel_from_snake(identifier: str) -> str:
    return NAME_WORDS.resolve(identifier, "camelCase")


# The C ABI headers give each support type and constant a C++ name, such as ::polyglue::abi::Token for polyglue_token and ::polyglue::abi::listI32 for POLYGLUE_LIST_I32. Generated C++ uses those names, and a name of the module itself stays as it is.
def cpp_abi_name(name: str) -> str:
    if name.startswith("polyglue_"):
        return "::polyglue::abi::" + "".join(part.capitalize() for part in name.removeprefix("polyglue_").split("_"))

    if name.startswith("POLYGLUE_"):
        first, *rest = name.removeprefix("POLYGLUE_").lower().split("_")
        return "::polyglue::abi::" + first + "".join(part.capitalize() for part in rest)

    return name
