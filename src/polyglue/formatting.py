from dataclasses import dataclass
from pathlib import PurePosixPath

from polyglue.source_layout import SourceLayout
from polyglue.source_span import SourceSpan
from polyglue.source_syntax import SourceSyntax

KEYS = ("indent", "indent_style", "line_endings", "final_newline", "line_length", "max_blank_lines", "brace_style", "quotes", "sort_imports")
BRACE_STYLES = ("same_line", "next_line")
QUOTE_MARKS = {"single": "'", "double": '"'}
# The targets that honor each option only some languages can follow. A line break can end a statement in Swift, Kotlin and JavaScript, the order of C includes carries meaning, and the imports of Java, Kotlin and Python are already sorted or absent.
OPTION_TARGETS = {
    "line_length": ("c", "cpp", "swift", "objc", "java", "kotlin", "dart", "wasm", "javascript", "typescript", "python", "csharp"),
    "brace_style": ("c", "cpp", "objc", "java", "dart", "csharp"),
    "quotes": ("dart", "flutter", "wasm", "javascript", "typescript", "python"),
    "sort_imports": ("swift", "dart", "wasm", "javascript", "typescript", "csharp"),
}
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
    line_length: int | None = None
    max_blank_lines: int | None = None
    brace_style: str | None = None
    quotes: str | None = None
    sort_imports: bool = False

    # The first option that is set and that the target cannot honor.
    def unsupported(self, target: str) -> str | None:
        return next((option for option, targets in OPTION_TARGETS.items() if target not in targets and getattr(self, option)), None)

    def apply(self, name: str, contents: bytes, span: SourceSpan) -> bytes:
        # An empty source, such as the __init__.py of a Python package, stays empty.
        if self == Formatting() or not contents:
            return contents

        suffix = PurePosixPath(name).suffix
        syntax = SourceSyntax.of(name)
        text = contents.decode("utf-8")

        if syntax is not None and (self.sort_imports or self.quotes or self.brace_style or self.max_blank_lines is not None):
            text = self.arrange(SourceLayout(syntax, name, text, span))

        lines = text.split("\n")
        ended = text.endswith("\n")

        if ended:
            lines.pop()

        if suffix not in DATA_SUFFIXES and (self.indent is not None or self.indent_style is not None):
            unit = INDENT_UNITS.get(suffix, 4)
            lines = [self.reindent(line, unit) for line in lines]

        if syntax is not None and self.line_length is not None:
            width = self.indent or INDENT_UNITS.get(suffix, 4)
            layout = SourceLayout(syntax, name, "\n".join(lines), span)
            layout.wrap(self.line_length, "\t" if self.indent_style == "tabs" else " " * width, width)
            lines = layout.text().split("\n")

        newline = "\r\n" if self.line_endings == "crlf" else "\n"
        final = ended if self.final_newline is None else self.final_newline
        return (newline.join(lines) + (newline if final and lines else "")).encode("utf-8")

    def arrange(self, layout: SourceLayout) -> str:
        if self.sort_imports:
            layout.sort_imports()

        if self.quotes is not None:
            layout.quote(QUOTE_MARKS[self.quotes])

        if self.brace_style == "next_line":
            layout.move_braces_down()

        if self.brace_style == "same_line":
            layout.move_braces_up()

        if self.max_blank_lines is not None:
            layout.limit_blank_lines(self.max_blank_lines)

        return layout.text()

    def reindent(self, line: str, unit: int) -> str:
        stripped = line.lstrip(" ")

        if not stripped:
            return line

        levels, rest = divmod(len(line) - len(stripped), unit)
        step = "\t" if self.indent_style == "tabs" else " " * (self.indent or unit)
        return step * levels + " " * rest + stripped
