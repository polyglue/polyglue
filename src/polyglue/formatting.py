from dataclasses import dataclass
from pathlib import PurePosixPath

KEYS = ("indent", "indent_style", "line_endings", "final_newline")
INDENT_STYLES = ("spaces", "tabs")
LINE_ENDINGS = ("lf", "crlf")

# The indentation step each family of templates is written with. Indentation is rescaled step by step, so alignment spaces below one step stay as they are.
INDENT_UNITS = {".dart": 2, ".props": 2}

# Data files keep their indentation, because JSON is hashed as written and YAML forbids tabs. Their line endings and final newline still follow the settings.
DATA_SUFFIXES = frozenset({".json", ".yaml", ".yml"})


@dataclass(frozen=True, slots=True)
class Formatting:
    indent: int | None = None
    indent_style: str | None = None
    line_endings: str | None = None
    final_newline: bool | None = None

    def apply(self, name: str, contents: bytes) -> bytes:
        if self == Formatting():
            return contents

        suffix = PurePosixPath(name).suffix
        text = contents.decode("utf-8")
        lines = text.split("\n")
        ended = text.endswith("\n")

        if ended:
            lines.pop()

        if suffix not in DATA_SUFFIXES and (self.indent is not None or self.indent_style is not None):
            unit = INDENT_UNITS.get(suffix, 4)
            lines = [self.reindent(line, unit) for line in lines]

        newline = "\r\n" if self.line_endings == "crlf" else "\n"
        final = ended if self.final_newline is None else self.final_newline
        return (newline.join(lines) + (newline if final and lines else "")).encode("utf-8")

    def reindent(self, line: str, unit: int) -> str:
        stripped = line.lstrip(" ")

        if not stripped:
            return line

        levels, rest = divmod(len(line) - len(stripped), unit)
        step = "\t" if self.indent_style == "tabs" else " " * (self.indent or unit)
        return step * levels + " " * rest + stripped
