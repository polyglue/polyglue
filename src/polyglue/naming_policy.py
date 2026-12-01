from collections.abc import Mapping
from dataclasses import dataclass, field

from polyglue.name_words import NAME_WORDS
from polyglue.naming_rule import NamingRule

CASES = ("PascalCase", "camelCase", "snake_case", "SCREAMING_SNAKE_CASE")
CATEGORIES = ("types", "records", "interfaces", "enums", "flags", "callbacks", "methods", "async_methods", "fields", "parameters", "enum_values", "constants")
PARENTS = {"records": "types", "interfaces": "types", "enums": "types", "flags": "types", "callbacks": "types", "async_methods": "methods"}
CPP_DEFAULTS = {"types": NamingRule("PascalCase", "", ""), "methods": NamingRule("camelCase", "", ""), "fields": NamingRule("camelCase", "", ""), "parameters": NamingRule("camelCase", "", ""), "enum_values": NamingRule("PascalCase", "", ""), "constants": NamingRule("SCREAMING_SNAKE_CASE", "", "")}


@dataclass(frozen=True, slots=True)
class NamingPolicy:
    rules: Mapping[str, NamingRule] = field(default_factory=dict)

    # A category inherits each unset property from its parent category and then from the built-in default.
    def rule(self, category: str) -> NamingRule:
        configured = self.rules.get(category, NamingRule())
        parent = self.rule(PARENTS[category]) if category in PARENTS else CPP_DEFAULTS[category]
        case = configured.case if configured.case is not None else parent.case
        prefix = configured.prefix if configured.prefix is not None else parent.prefix
        suffix = configured.suffix if configured.suffix is not None else parent.suffix
        return NamingRule(case, prefix, suffix)

    def apply(self, category: str, name: str) -> str:
        rule = self.rule(category)
        return f"{rule.prefix}{NAME_WORDS.resolve(name, rule.case)}{rule.suffix}"


DEFAULT_NAMING = NamingPolicy()
