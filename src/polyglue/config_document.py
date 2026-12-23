from dataclasses import dataclass
from pathlib import Path

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

type ConfigValue = str | bool | int | None | list[ConfigValue] | dict[str, ConfigValue]


# A configuration file keeps the location of every key, so a diagnostic points at the key it is about.
@dataclass(frozen=True, slots=True)
class ConfigDocument:
    path: Path
    value: ConfigValue
    locations: dict[str, SourceSpan]
    # The hash of the exact bytes this document was read from.
    digest: str

    def span(self, key: str | None = None) -> SourceSpan:
        while key:
            span = self.locations.get(key)

            if span is not None:
                return span

            key = key.rpartition(".")[0]

        return SourceSpan(self.path.as_posix(), 1, 1, 1, 1, 0, 0)

    def error(self, code: str, message: str, key: str | None = None) -> SemanticError:
        return SemanticError(code, message, self.span(key))
