import re

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

KEYWORDS = frozenset(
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


# Runtime and helper names use these segments after polyglue_. Generated names always add segments after the prefix, so only a prefix of exactly polyglue and one of these segments can reproduce a runtime name, such as POLYGLUE_INVALID_ARGUMENT from module invalid and constant argument.
RESERVED_C_SEGMENTS = frozenset(
    {
        "abi",
        "array",
        "async",
        "attachment",
        "bool",
        "bridge",
        "building",
        "byte",
        "bytes",
        "cancel",
        "cancellation",
        "closed",
        "context",
        "contract",
        "conversion",
        "cpp",
        "dart",
        "data",
        "date",
        "deadline",
        "default",
        "destroy",
        "drain",
        "duplicate",
        "error",
        "executor",
        "float",
        "from",
        "generated",
        "host",
        "incompatible",
        "internal",
        "invalid",
        "jni",
        "lease",
        "list",
        "materialize",
        "max",
        "missing",
        "mutable",
        "not",
        "notification",
        "ok",
        "owned",
        "precision",
        "private",
        "provider",
        "reentrant",
        "resource",
        "result",
        "runtime",
        "scalar",
        "scheduler",
        "stale",
        "status",
        "stream",
        "submit",
        "task",
        "ticket",
        "time",
        "to",
        "token",
        "unavailable",
        "unsupported",
        "value",
        "wasm",
        "wrong",
    }
)


def reserved_c_prefix(prefix: str) -> bool:
    parts = prefix.split("_")
    return parts[0] == "polyglue" and (len(parts) == 1 or (len(parts) == 2 and parts[1] in RESERVED_C_SEGMENTS))


def valid_cpp_namespace(name: str) -> bool:
    parts = name.split("::")
    return parts[0] not in {"std", "polyglue"} and all(NAMESPACE_SEGMENT.fullmatch(part) and "__" not in part and part not in KEYWORDS for part in parts)


def valid_cpp_identifier(name: str) -> bool:
    return CPP_IDENTIFIER.fullmatch(name) is not None and "__" not in name and name not in KEYWORDS


def valid_clang_module(name: str) -> bool:
    return CLANG_MODULE.fullmatch(name) is not None and name not in KEYWORDS


def lower_names(name: str, span: SourceSpan, *, type_name: bool = False, c_prefixed: bool = False) -> tuple[str, str]:
    first = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", name)
    second = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", first)
    words = second.lower().strip("_").split("_")
    identifier = "_".join(word for word in words if word)
    pascal = "".join(word.capitalize() for word in words)
    camel = pascal[:1].lower() + pascal[1:]
    cpp_name = pascal if type_name else camel

    if not identifier or not identifier[0].isalpha() or (not c_prefixed and identifier in KEYWORDS) or cpp_name in KEYWORDS:
        raise SemanticError("NATIVE_NAME", f"Name cannot be emitted as a native identifier: {name}", span)

    return identifier, cpp_name


def camel_from_snake(identifier: str) -> str:
    head, *rest = identifier.split("_")
    return head + "".join(word.capitalize() for word in rest)
