from collections.abc import Mapping
from dataclasses import dataclass, field

from polyglue.file_naming import FileNaming
from polyglue.name_words import NAME_WORDS, NameWords
from polyglue.naming_rule import NamingRule

CASES = ("PascalCase", "camelCase", "snake_case", "SCREAMING_SNAKE_CASE")
# The category of the generated files, which no declaration has. File names also accept kebab-case, which no identifier can use.
FILES = "files"
FILE_CASES = (*CASES, "kebab-case")
# Swift argument labels: every parameter labeled with its name, the first label omitted, or every label omitted.
LABEL_POLICIES = ("parameter_names", "omit_first", "omit_all")
CATEGORIES = ("types", "records", "interfaces", "enums", "flags", "callbacks", "methods", "async_methods", "fields", "parameters", "enum_values", "constants")
PARENTS = {"records": "types", "interfaces": "types", "enums": "types", "flags": "types", "callbacks": "types", "async_methods": "methods"}
CPP_DEFAULTS = {"types": NamingRule("PascalCase", "", ""), "methods": NamingRule("camelCase", "", ""), "fields": NamingRule("camelCase", "", ""), "parameters": NamingRule("camelCase", "", ""), "enum_values": NamingRule("PascalCase", "", ""), "constants": NamingRule("SCREAMING_SNAKE_CASE", "", "")}
# Swift spells enum cases and constants in camelCase.
SWIFT_DEFAULTS = CPP_DEFAULTS | {"enum_values": NamingRule("camelCase", "", ""), "constants": NamingRule("camelCase", "", "")}
# Dart spells enum values, flags members and constants in camelCase.
DART_DEFAULTS = CPP_DEFAULTS | {"enum_values": NamingRule("camelCase", "", ""), "constants": NamingRule("camelCase", "", "")}
# Objective-C spells constants in PascalCase behind the class prefix.
OBJC_DEFAULTS = CPP_DEFAULTS | {"constants": NamingRule("PascalCase", "", "")}
# Python follows PEP 8: snake_case methods, fields and parameters, and SCREAMING_SNAKE_CASE enum members and constants.
PYTHON_DEFAULTS = CPP_DEFAULTS | {"methods": NamingRule("snake_case", "", ""), "fields": NamingRule("snake_case", "", ""), "parameters": NamingRule("snake_case", "", ""), "enum_values": NamingRule("SCREAMING_SNAKE_CASE", "", "")}
# Java and Kotlin spell enum constants in SCREAMING_SNAKE_CASE.
JVM_DEFAULTS = CPP_DEFAULTS | {"enum_values": NamingRule("SCREAMING_SNAKE_CASE", "", "")}

# C# uses PascalCase methods, properties and constants, and only a genuinely async operation gets the Async suffix.
CSHARP_DEFAULTS = CPP_DEFAULTS | {"methods": NamingRule("PascalCase", "", ""), "async_methods": NamingRule(None, None, "Async"), "fields": NamingRule("PascalCase", "", ""), "constants": NamingRule("PascalCase", "", "")}


@dataclass(frozen=True, slots=True)
class NamingPolicy:
    rules: Mapping[str, NamingRule] = field(default_factory=dict)
    labels: str = "parameter_names"
    defaults: Mapping[str, NamingRule] = field(default_factory=lambda: CPP_DEFAULTS)
    # The splitter of the public names. C names always use the default acronyms, so the naming settings never change the ABI.
    words: NameWords = NAME_WORDS

    # A category inherits each unset property from its parent category and then from the built-in default.
    def rule(self, category: str) -> NamingRule:
        configured = self.rules.get(category, NamingRule())
        parent = self.rule(PARENTS[category]) if category in PARENTS else self.defaults[category]

        # A target default for a child category, such as the C# Async suffix, sits between the configuration and the parent category.
        default = self.defaults.get(category, NamingRule()) if category in PARENTS else NamingRule()
        case = next(value for value in (configured.case, default.case, parent.case) if value is not None)
        prefix = next(value for value in (configured.prefix, default.prefix, parent.prefix) if value is not None)
        suffix = next(value for value in (configured.suffix, default.suffix, parent.suffix) if value is not None)
        return NamingRule(case, prefix, suffix)

    @property
    def files(self) -> FileNaming:
        return FileNaming(self.rules.get(FILES, NamingRule()), self.words)

    def apply(self, category: str, name: str) -> str:
        rule = self.rule(category)
        return f"{rule.prefix}{self.words.resolve(name, rule.case)}{rule.suffix}"


DEFAULT_NAMING = NamingPolicy()
