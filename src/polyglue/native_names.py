import re

from polyglue.name_words import NAME_WORDS
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The object-like macros and the function-like assert that the C standard library defines in lowercase, and the system names the GNU dialects define on Linux and Android. A name in a header fails wherever one of them is defined first, so they are reserved like the keywords.
LIBRARY_MACROS = frozenset(["assert", "errno", "linux", "stderr", "stdin", "stdout", "unix"])
# The macros of the C and math headers whose names an app may give a constant. The generated headers include those headers.
CONSTANT_MACROS = frozenset(["DOMAIN", "EOF", "HUGE", "INFINITY", "NAN", "NULL", "OVERFLOW", "PLOSS", "SING", "TLOSS", "UNDERFLOW"])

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
        "typeof",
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


# The folder of the files of a module on the include path, which follows the name of the module, such as app/shop for app.shop.
def module_folder(module: tuple[str, ...]) -> str:
    return "/".join(part.replace("_", "-") for part in module)


def valid_cpp_namespace(name: str) -> bool:
    parts = name.split("::")
    return not {"std", "polyglue"} & {*parts} and all(NAMESPACE_SEGMENT.fullmatch(part) and "__" not in part and part not in KEYWORDS for part in parts)


def valid_cpp_identifier(name: str) -> bool:
    return CPP_IDENTIFIER.fullmatch(name) is not None and "__" not in name and name not in KEYWORDS


def valid_clang_module(name: str) -> bool:
    return CLANG_MODULE.fullmatch(name) is not None and name not in KEYWORDS


def lower_names(name: str, span: SourceSpan, *, type_name: bool = False, c_prefixed: bool = False) -> tuple[str, str]:
    identifier = NAME_WORDS.resolve(name, "snake_case")
    cpp_name = NAME_WORDS.resolve(name, "PascalCase" if type_name else "camelCase")

    if not identifier or not identifier[0].isalpha() or (not c_prefixed and (identifier in KEYWORDS or cpp_name in KEYWORDS)):
        raise SemanticError("NATIVE_NAME", f"Name cannot be emitted as a native identifier: {name}", span)

    return identifier, cpp_name


def camel_from_snake(identifier: str) -> str:
    return NAME_WORDS.resolve(identifier, "camelCase")
