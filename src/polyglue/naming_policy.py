import re
from collections.abc import Mapping
from dataclasses import dataclass, field

from polyglue.naming_rule import NamingRule

CASES = ("PascalCase", "camelCase", "snake_case", "SCREAMING_SNAKE_CASE")
CATEGORIES = ("types", "records", "interfaces", "enums", "flags", "callbacks", "methods", "async_methods", "fields", "parameters", "enum_values", "constants")
_PARENTS = {"records": "types", "interfaces": "types", "enums": "types", "flags": "types", "callbacks": "types", "async_methods": "methods"}
_CPP_DEFAULTS = {"types": NamingRule("PascalCase", "", ""), "methods": NamingRule("camelCase", "", ""), "fields": NamingRule("camelCase", "", ""), "parameters": NamingRule("camelCase", "", ""), "enum_values": NamingRule("PascalCase", "", ""), "constants": NamingRule("SCREAMING_SNAKE_CASE", "", "")}


@dataclass(frozen=True, slots=True)
class NamingPolicy:
    rules: Mapping[str, NamingRule] = field(default_factory=dict)

    # A category inherits each unset property from its parent category and then from the built-in default.
    def rule(self, category: str) -> NamingRule:
        configured = self.rules.get(category, NamingRule())
        parent = self.rule(_PARENTS[category]) if category in _PARENTS else _CPP_DEFAULTS[category]
        case = configured.case if configured.case is not None else parent.case
        prefix = configured.prefix if configured.prefix is not None else parent.prefix
        suffix = configured.suffix if configured.suffix is not None else parent.suffix
        return NamingRule(case, prefix, suffix)

    def apply(self, category: str, name: str) -> str:
        rule = self.rule(category)
        words = split_words(name)

        if rule.case == "PascalCase":
            stem = "".join(word.capitalize() for word in words)
        elif rule.case == "camelCase":
            pascal = "".join(word.capitalize() for word in words)
            stem = pascal[:1].lower() + pascal[1:]
        elif rule.case == "snake_case":
            stem = "_".join(words)
        else:
            stem = "_".join(words).upper()

        return f"{rule.prefix}{stem}{rule.suffix}"


def split_words(name: str) -> list[str]:
    first = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", name)
    second = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", first)
    return [word for word in second.lower().split("_") if word]


DEFAULT_NAMING = NamingPolicy()
