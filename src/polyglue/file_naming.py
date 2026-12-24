from dataclasses import dataclass, field

from polyglue.name_words import NAME_WORDS, NameWords
from polyglue.naming_rule import NamingRule


# The names of the generated files of one target. Each target writes its files with a built-in name, which stays as it is until the configuration sets a case or an affix.
@dataclass(frozen=True, slots=True)
class FileNaming:
    rule: NamingRule = field(default_factory=NamingRule)
    words: NameWords = NAME_WORDS

    def stem(self, name: str) -> str:
        stem = name if self.rule.case is None else self.words.resolve(name, self.rule.case)
        return f"{self.rule.prefix or ''}{stem}{self.rule.suffix or ''}"
