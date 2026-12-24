import re
from itertools import groupby

from polyglue.source_scanner import CLOSING, OPENING, SourceScanner
from polyglue.source_span import SourceSpan
from polyglue.source_syntax import SourceSyntax
from polyglue.source_token import SourceToken

NEWLINE = SourceToken("newline", "\n")
# The words that continue the statement a closing brace ends.
CONTINUATIONS = frozenset({"else", "catch", "finally"})
# What a brace follows when it opens a value or a function literal instead of a block.
VALUE_MARKS = frozenset({"=", ",", "(", "[", "{", ":", "]", "@", "^", "?"})
Line = list[SourceToken]


# Changes the layout of one rendered source. Every pass moves whitespace between tokens, except the ones that swap whole import lines and the quotes of simple text.
class SourceLayout:
    def __init__(self, syntax: SourceSyntax, name: str, text: str, span: SourceSpan) -> None:
        self.syntax = syntax
        self.name = name
        self.span = span
        self.lines = self.split(text)

    # The lines of the source. A token that spans lines belongs to the line it starts on.
    def split(self, text: str) -> list[Line]:
        lines: list[Line] = [[]]

        for token in SourceScanner(self.syntax, self.name, text, self.span).tokens():
            if token.kind == "newline":
                lines.append([])
            else:
                lines[-1].append(token)

        return lines

    def text(self) -> str:
        return "\n".join("".join(token.text for token in line) for line in self.lines)

    @staticmethod
    def code(line: Line) -> Line:
        return [token for token in line if token.kind != "space"]

    @staticmethod
    def margin(line: Line) -> str:
        return line[0].text if line and line[0].kind == "space" else ""

    # Sorts each block of consecutive one-line imports. A comment, a blank line, an import with side effects and any other statement end a block, so the order that carries meaning stays.
    def sort_imports(self) -> None:
        arranged: list[Line] = []

        for (_, statement), entries in groupby(enumerate(self.lines), key=lambda entry: self.import_block(*entry)):
            block = [line for _, line in entries]
            arranged += sorted(block, key=self.import_order) if statement else block

        self.lines = arranged

    # The consecutive imports of one statement form a block, and every other line is a block of its own.
    def import_block(self, index: int, line: Line) -> tuple[int, str]:
        found = self.import_match(line)
        return (-1, "export" if found[0].startswith("export") else "import") if found is not None else (index, "")

    def import_match(self, line: Line) -> re.Match[str] | None:
        return self.syntax.imports.fullmatch("".join(token.text for token in line).rstrip()) if self.syntax.imports is not None else None

    # Dart orders the libraries of the SDK, then packages, then the files of the package.
    def import_order(self, line: Line) -> tuple[int, str]:
        found = self.import_match(line)
        assert found is not None
        rank = next((rank for rank, scheme in enumerate(("dart:", "package:")) if found["path"].startswith(scheme)), 2)
        return rank, found["path"].casefold()

    # Changes the quotes of a text that contains no quote of either kind, so no escape has to change.
    def quote(self, mark: str) -> None:
        other = "'" if mark == '"' else '"'

        if not self.syntax.either_quote:
            return

        for line in self.lines:
            for index, token in enumerate(line):
                if token.kind == "literal" and token.text.endswith(other) and token.text.count(other) == 2 and mark not in token.text:
                    line[index] = SourceToken("literal", token.text.replace(other, mark))

    def limit_blank_lines(self, limit: int) -> None:
        kept: list[Line] = []
        blank = 0

        for index, line in enumerate(self.lines):
            blank = 0 if self.code(line) else blank + 1

            # The last entry is the end of the text after its final newline.
            if blank <= limit or index == len(self.lines) - 1:
                kept.append(line)

        self.lines = kept

    def move_braces_down(self) -> None:
        margins = self.closing_margins()
        moved: list[Line] = []

        for index, line in enumerate(self.lines):
            code = self.code(line)

            # An else, catch or finally leaves the line of the brace that closes the block before it.
            if len(code) > 1 and code[0].text == "}" and self.continues(code[1:]):
                margin = self.margin(line)
                moved.append([SourceToken("space", margin), code[0]])
                line = [SourceToken("space", margin), *line[line.index(code[1]) :]]
                code = code[1:]

            if index in margins and self.opens_block(line, code):
                end = len(line) - 1 - line[::-1].index(code[-1])
                moved.append(line[: end - 1])
                line = [SourceToken("space", margins[index]), code[-1]]

            moved.append(line)

        self.lines = moved

    # The margin of the closing brace by the line its opening brace ends, for the braces directly inside a block or outside every bracket.
    def closing_margins(self) -> dict[int, str]:
        margins: dict[int, str] = {}
        opened: list[tuple[str, int]] = []

        for index, line in enumerate(self.lines):
            for token in line:
                if token.kind != "mark":
                    continue

                if token.text in OPENING:
                    opened.append((token.text, index))
                elif token.text in CLOSING and opened and OPENING.index(opened[-1][0]) == CLOSING.index(token.text):
                    _, start = opened.pop()

                    # The last brace of a line closes before the others of that line.
                    if token.text == "}" and start != index and not (opened and opened[-1][0] in "(["):
                        margins.setdefault(start, self.margin(line))

        return margins

    @staticmethod
    def continues(code: Line) -> bool:
        word = code[1] if code[0].text == "@" and len(code) > 1 else code[0]
        return word.text in CONTINUATIONS

    # Whether the line ends with the brace of a block that follows its header after a space.
    @staticmethod
    def opens_block(line: Line, code: Line) -> bool:
        if len(code) < 2 or code[-1] != ("mark", "{") or line[-2].kind != "space":
            return False

        before = code[-2]
        arrow = "".join(token.text for token in code[-3:-1]) in {"=>", "->"}
        return not arrow and before.kind != "comment" and before.text not in VALUE_MARKS and before.text != "return"

    def move_braces_up(self) -> None:
        joined: list[Line] = []

        for line in self.lines:
            code = self.code(line)
            before = self.code(joined[-1]) if joined else []

            if before and before[-1].kind not in {"comment", "directive"}:
                opens = [token.text for token in code] == ["{"] and before[-1].text not in {";", "{", "}", ",", "(", "[", ":", "="}
                continues = bool(code) and [token.text for token in before] == ["}"] and self.continues(code)

                if opens or continues:
                    joined[-1] = [*self.trimmed(joined[-1]), SourceToken("space", " "), *line[line.index(code[0]) :]]
                    continue

            joined.append(line)

        self.lines = joined

    @staticmethod
    def trimmed(line: Line) -> Line:
        return line[:-1] if line[-1].kind == "space" else line

    # Breaks each line over the limit where a line break carries no meaning. A line without such a place, such as a long comment, stays longer.
    def wrap(self, limit: int, step: str, width: int) -> None:
        wrapped: list[Line] = []
        depth = 0

        for line in self.lines:
            margin = self.margin(line)
            rest = line

            while not any("\n" in token.text for token in rest) and self.columns(rest, width) > limit:
                cut = self.cut(rest, limit, width, depth)

                if cut is None:
                    break

                head = rest[:cut]
                depth = self.depth(head, depth)
                wrapped.append(self.trimmed(head))
                rest = [SourceToken("space", margin + step * 2), *self.stripped(rest[cut:])]

            depth = self.depth(rest, depth)
            wrapped.append(rest)

        self.lines = wrapped

    @staticmethod
    def columns(line: Line, width: int) -> int:
        return len("".join(token.text for token in line).expandtabs(width))

    @staticmethod
    def stripped(line: Line) -> Line:
        return line[1:] if line[0].kind == "space" else line

    @staticmethod
    def depth(line: Line, depth: int) -> int:
        for token in line:
            if token.kind == "mark":
                depth += (token.text in OPENING) - (token.text in CLOSING)

        return depth

    # The index of the token that starts the next line: the last place inside the limit in the fewest brackets, or the first place after it.
    def cut(self, line: Line, limit: int, width: int, depth: int) -> int | None:
        places: list[tuple[int, int]] = []
        column = 0

        for index, token in enumerate(line):
            depth = self.depth([token], depth)
            column += len(token.text.expandtabs(width))

            if not self.breaks(line, index, depth):
                continue

            following = next((entry for entry in line[index + 1 :] if entry.kind != "space"), None)

            if following is None or following.kind == "comment" or following.text in CLOSING:
                continue

            if column > limit and places:
                break

            places.append((depth, index + 1))

            if column > limit:
                break

        return min(places, key=lambda place: (place[0], -place[1]))[1] if places else None

    # Whether a new line may follow the token: after a comma or an opening parenthesis, and after a logical operator between spaces.
    def breaks(self, line: Line, index: int, depth: int) -> bool:
        token = line[index]

        if token.kind != "mark" or (self.syntax.significant_lines and depth < 1):
            return False

        if token.text in ",(":
            return True

        return token.text in "&|" and 1 < index < len(line) - 1 and line[index - 1] == token and line[index - 2].kind == "space" and line[index + 1].kind == "space"
