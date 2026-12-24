import re

from snippets.chunk import Chunk
from snippets.chunk_kind import ChunkKind
from snippets.syntax import Syntax

STRING = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|`(?:\\.|[^`\\])*`')
# A name before a colon in the middle of a line is a label or a key, such as an argument label of Swift and Objective-C, and the last name inside [receiver name] is a message.
WORD = re.compile(r"(?<![\w.@])(?<!->)(?<!::)(?!(?<! in )(?<=[\w\])] )\w+\])[A-Za-z_]\w*+(?!:[^:\n])")
SCOPED = re.compile(r"\((?:await\s+)?[\w.:]+(?:<[^()]*?>)?[\s*&]+(\w+)\s*(?:=(?!=)|:|in\b|of\b)")
# The variable that a type test declares in Java and C#.
MATCHED = re.compile(r"\b(?:instanceof|is)\s+[^()&|;]*[\w>}]\s+(\w+)\s*(?=[)&|?])")
# The parameters of a function or a lambda in the languages that put the type first.
PARAMETER = re.compile(r"(?<=[(,])\s*(?!return\b|new\b|await\b|throw\b)[\w.:]*[\w.](?:<[^()]*?>)?\??[\s*&]+(\w+)\s*(?=[,)])")
# The parameters of a lambda, before its arrow or, in Swift, before the word in.
LAMBDA = re.compile(r"\((\w+(?:\s*:[^()]*)?(?:,\s*\w+(?:\s*:[^()]*)?)*)\)\s*[-=]>|(?<![\w.])(\w+)(?:\s+->|\s*=>)|\{\s*((?:\w+\s*,\s*)*\w+)\s+(?:->|in\b)")
INTERPOLATED = re.compile(r"[$\\]?[{(]([^{}()]*(?:\([^()]*\))?[^{}()]*)[)}]|\$(\w+)")


class Splitter:
    """Splits a snippet into its top-level chunks. Snippets are formatted code, so a chunk starts at the first column outside every bracket."""

    def __init__(self, syntax: Syntax) -> None:
        self.syntax = syntax

    def split(self, text: str) -> list[Chunk]:
        return [self.chunk("\n".join(lines).rstrip() + "\n") for lines in self.groups(text) if any(line.strip() for line in lines)]

    def groups(self, text: str) -> list[list[str]]:
        groups: list[list[str]] = [[]]
        depth = 0
        prefixed = False

        for line in text.split("\n"):
            starts = bool(line) and not line[0].isspace() and depth <= 0 and not prefixed and not self.syntax.continuation.match(line)

            if starts and any(part.strip() for part in groups[-1]):
                groups.append([])

            groups[-1].append(line)
            depth += self.depth(line)
            prefixed = bool(self.syntax.prefix.match(line)) or (prefixed and not line.strip())

        return groups

    def depth(self, line: str) -> int:
        code = self.syntax.comment.sub("", STRING.sub("", line))
        opened = sum(code.count(mark) for mark in "([{") - sum(code.count(mark) for mark in ")]}")
        return opened + len(self.syntax.opening.findall(line)) - len(self.syntax.closing.findall(line))

    def chunk(self, text: str) -> Chunk:
        code = "\n".join(line for line in text.split("\n") if not self.syntax.prefix.match(line) or self.syntax.opening.match(line)).strip()
        kind = self.kind(text, code)
        return Chunk(kind, text, frozenset(self.names(kind, code)), frozenset(self.words(code) - self.inner(code)))

    def kind(self, text: str, code: str) -> ChunkKind:
        if self.syntax.imports.match(code):
            return ChunkKind.IMPORT

        if self.syntax.methods.match(text):
            return ChunkKind.METHOD

        return ChunkKind.DECLARATION if self.syntax.declarations.match(code) else ChunkKind.STATEMENT

    def names(self, kind: ChunkKind, code: str) -> list[str]:
        if kind is ChunkKind.IMPORT:
            return self.syntax.imported(code)

        for pattern in self.syntax.bindings:
            match = pattern.match(code)

            if match is not None:
                # A qualified name defines a member that is declared elsewhere.
                return [] if "::" in match.group(1) else re.findall(r"\w+", match.group(1))

        return []

    # The names that the chunk declares for its own body, which it never takes from other code.
    def inner(self, code: str) -> set[str]:
        lines = [line.strip() for line in code.split("\n")[1:]]
        return {name for line in lines for name in self.names(self.kind(line, line), line)} | set(SCOPED.findall(code)) | set(MATCHED.findall(code)) | self.parameters(code)

    # The parameters that the chunk uses only inside the function that takes them. The name of a parameter may also stand for a variable outside that function.
    def parameters(self, code: str) -> set[str]:
        outside: dict[str, str] = {}
        found = [(match.start(), function_end(code, match.start()), [match.group(1)]) for match in PARAMETER.finditer(code)]
        found += [(match.start(), lambda_end(code, match.end()), re.findall(r"(?:^|,)\s*(\w+)", match.group(match.lastindex or 0))) for match in LAMBDA.finditer(code)]

        for start, end, names in found:
            for name in names:
                text = outside.get(name, code)
                outside[name] = text[:start] + re.sub(r"\w", " ", text[start:end]) + text[end:]

        return {name for name, text in outside.items() if name not in self.words(text)}

    def words(self, code: str) -> set[str]:
        plain = self.syntax.comment.sub("", STRING.sub(" ", code))
        inserted = " ".join(" ".join(part) for text in STRING.findall(code) for part in INTERPOLATED.findall(text))
        return set(WORD.findall(plain)) | set(WORD.findall(inserted))


# Finds the end of a lambda from its arrow: the bracket, the comma or the semicolon that closes the expression around it.
def lambda_end(code: str, start: int) -> int:
    depth = 0

    for index in range(start, len(code)):
        depth += {"(": 1, "[": 1, "{": 1, ")": -1, "]": -1, "}": -1}.get(code[index], 0)

        if depth < 0 or (depth == 0 and code[index] in ",;"):
            return index

    return len(code)


# Finds the end of the function whose parameter list holds a position: the end of its braces, or the end of the text for a function without them.
def function_end(code: str, start: int) -> int:
    opened = code.find("{", start)
    depth = 0

    for index in range(opened if opened >= 0 else len(code), len(code)):
        depth += {"{": 1, "}": -1}.get(code[index], 0)

        if depth == 0:
            return index

    return len(code)
