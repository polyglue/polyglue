from polyglue.name_words import NAME_WORDS, NameWords
from polyglue.native_field import NativeField

KEYWORDS = frozenset(
    [
        "Any",
        "Self",
        "actor",
        "any",
        "as",
        "associatedtype",
        "await",
        "borrowing",
        "break",
        "case",
        "catch",
        "class",
        "consuming",
        "continue",
        "default",
        "defer",
        "deinit",
        "do",
        "else",
        "enum",
        "extension",
        "fallthrough",
        "false",
        "fileprivate",
        "for",
        "func",
        "guard",
        "if",
        "import",
        "in",
        "init",
        "inout",
        "internal",
        "is",
        "isolated",
        "let",
        "nil",
        "nonisolated",
        "open",
        "operator",
        "package",
        "precedencegroup",
        "private",
        "protocol",
        "public",
        "repeat",
        "rethrows",
        "return",
        "self",
        "sending",
        "some",
        "static",
        "struct",
        "subscript",
        "super",
        "switch",
        "throw",
        "throws",
        "true",
        "try",
        "typealias",
        "var",
        "where",
        "while",
    ]
)


def swift_identifier(name: str) -> str:
    return f"`{name}`" if name in KEYWORDS else name


# Swift reads every other keyword as a label, and `_` omits the label at the call site.
def swift_label(name: str) -> str:
    return f"`{name}`" if name in {"inout", "let", "var"} else name


# Every keyword except inout is an argument label of a call as it is.
def swift_call_label(name: str) -> str:
    return f"`{name}`" if name == "inout" else name


def swift_argument(name: str) -> str:
    return "" if name == "_" else f"{swift_call_label(name)}: "


# A method names each parameter after its label, or after the IDL name when the label is omitted. A name the body already uses takes a Value suffix.
def swift_parameters(arguments: tuple[NativeField, ...], reserved: frozenset[str] = frozenset(), words: NameWords = NAME_WORDS) -> tuple[str, ...]:
    names: list[str] = []

    for argument in arguments:
        name = argument.cpp_name if argument.cpp_name != "_" else words.resolve(argument.logical_name, "camelCase")

        while name in reserved or name in names:
            name += "Value"

        names.append(name)

    return tuple(names)


def swift_parameter(label: str, name: str) -> str:
    shown = swift_label(label)
    return shown if label == name else f"{shown} {swift_identifier(name)}"
