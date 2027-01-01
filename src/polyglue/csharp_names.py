from polyglue.name_words import NameWords

# The words C# never reads as a name.
KEYWORDS = frozenset(
    {
        "abstract",
        "as",
        "base",
        "bool",
        "break",
        "byte",
        "case",
        "catch",
        "char",
        "checked",
        "class",
        "const",
        "continue",
        "decimal",
        "default",
        "delegate",
        "do",
        "double",
        "else",
        "enum",
        "event",
        "explicit",
        "extern",
        "false",
        "finally",
        "fixed",
        "float",
        "for",
        "foreach",
        "goto",
        "if",
        "implicit",
        "in",
        "int",
        "interface",
        "internal",
        "is",
        "lock",
        "long",
        "namespace",
        "new",
        "null",
        "object",
        "operator",
        "out",
        "override",
        "params",
        "private",
        "protected",
        "public",
        "readonly",
        "ref",
        "return",
        "sbyte",
        "sealed",
        "short",
        "sizeof",
        "stackalloc",
        "static",
        "string",
        "struct",
        "switch",
        "this",
        "throw",
        "true",
        "try",
        "typeof",
        "uint",
        "ulong",
        "unchecked",
        "unsafe",
        "ushort",
        "using",
        "virtual",
        "void",
        "volatile",
        "while",
    }
)


class CsharpNames:
    # A keyword is a name with an at sign before it.
    @staticmethod
    def escape(name: str) -> str:
        return f"@{name}" if name in KEYWORDS else name

    # C# reserves lowercase type names for its own future keywords.
    @staticmethod
    def type_name(name: str) -> str:
        return f"@{name}" if name.islower() else name

    # The full name of a type of the app, which its YAML or IDL gives with dots.
    @staticmethod
    def full(name: str) -> str:
        return "global::" + ".".join(CsharpNames.escape(part) for part in name.split("."))

    # A name that starts from the one the IDL gives, such as the class of the module constants.
    @staticmethod
    def pascal(words: NameWords, parts: tuple[str, ...]) -> str:
        return "".join(words.resolve(part, "PascalCase") for part in parts)
