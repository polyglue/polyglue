import re
from collections.abc import Iterator

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.source_syntax import SourceSyntax
from polyglue.source_token import SourceToken

# A digit separator of C++ looks like a character literal, so a number is one token.
PLAIN = re.compile(r"(?P<newline>\n)|(?P<space>[^\S\n]+)|(?P<number>\d(?:'?\w)*)|(?P<word>\w+)")
REGULAR_EXPRESSION = re.compile(r"/(?:\\.|\[(?:\\.|[^\]\\\n])*\]|[^/\\\[\n])+/\w*")
# The words that a value follows in JavaScript, where a slash after any other word divides.
VALUE_WORDS = frozenset({"await", "case", "delete", "do", "else", "in", "instanceof", "new", "of", "return", "throw", "typeof", "void", "yield"})
OPENING = "([{"
CLOSING = ")]}"


# Splits a rendered source into tokens, so a layout pass never reads a literal, a comment or a directive as code. A source it cannot read fails, because changing it could change its meaning.
class SourceScanner:
    def __init__(self, syntax: SourceSyntax, name: str, text: str, span: SourceSpan) -> None:
        self.syntax = syntax
        self.name = name
        self.text = text
        self.span = span
        self.line_comment = re.compile(syntax.line_comment)

    def tokens(self) -> Iterator[SourceToken]:
        position = 0
        previous = SourceToken("newline", "")
        opens_line = True

        while position < len(self.text):
            token = self.token(position, previous, opens_line)
            position += len(token.text)
            yield token

            if token.kind not in {"space", "comment"}:
                opens_line = token.kind == "newline"
                previous = previous if opens_line else token

    def token(self, position: int, previous: SourceToken, opens_line: bool) -> SourceToken:
        syntax = self.syntax

        if opens_line and syntax.directive is not None and (directive := syntax.directive.match(self.text, position)):
            return SourceToken("directive", directive[0])

        if comment := self.line_comment.match(self.text, position):
            return SourceToken("comment", comment[0])

        if syntax.block_comments and self.text.startswith("/*", position):
            return SourceToken("comment", self.text[position : self.comment_end(position)])

        if literal := syntax.literal.match(self.text, position):
            return SourceToken("literal", self.text[position : self.literal_end(literal)])

        if syntax.text_call is not None and (call := syntax.text_call.match(self.text, position)):
            return SourceToken("literal", call[0])

        if plain := PLAIN.match(self.text, position):
            return SourceToken(str(plain.lastgroup), plain[0])

        if syntax.regular_expressions and self.starts_value(previous) and (expression := REGULAR_EXPRESSION.match(self.text, position)):
            return SourceToken("literal", expression[0])

        return SourceToken("mark", self.text[position])

    def starts_value(self, previous: SourceToken) -> bool:
        if previous.kind == "word":
            return previous.text in VALUE_WORDS

        return previous.kind == "newline" or (previous.kind == "mark" and previous.text not in CLOSING)

    def comment_end(self, start: int) -> int:
        depth = 0

        for edge in re.compile(r"/\*|\*/").finditer(self.text, start):
            if edge[0] == "*/":
                depth -= 1
            elif depth == 0 or self.syntax.nested_comments:
                depth += 1

            if depth == 0:
                return edge.end()

        raise self.unreadable("comment", start)

    def literal_end(self, literal: re.Match[str]) -> int:
        prefix, hashes, quote = literal["prefix"], literal["hashes"], literal["quote"]
        triple = len(quote) > 2
        position = literal.end()

        if prefix.endswith("R") and prefix in self.syntax.raw:
            delimiter = self.text[position : self.text.find("(", position)]
            end = self.text.find(f"){delimiter}{quote}", position)

            if end < 0:
                raise self.unreadable("text literal", literal.start())

            return end + len(delimiter) + 2

        verbatim = "@" in prefix
        raw = verbatim or prefix in self.syntax.raw or (triple and self.syntax.raw_triple)
        multiline = verbatim or triple or quote == "`"
        opener = self.opener(prefix, hashes, quote)
        escape = f"\\{hashes}"

        while position < len(self.text):
            if self.text.startswith(quote + hashes, position):
                position += len(quote + hashes)

                # A verbatim literal writes a quote as two quotes, and a raw one with three quotes can end with more of them.
                if verbatim and self.text.startswith(quote, position):
                    position += len(quote)
                    continue

                while triple and raw and self.text.startswith(quote[0], position):
                    position += 1

                return position

            if opener == "{" and self.text.startswith("{{", position):
                position += 2
            elif opener and self.text.startswith(opener, position):
                position = self.code_end(position + len(opener), literal.start()) + (len(opener) if set(opener) == {"{"} else 1)
            elif not raw and self.text.startswith(escape, position):
                position += len(escape) + 1
            elif self.text[position] == "\n" and not multiline:
                break
            else:
                position += 1

        raise self.unreadable("text literal", literal.start())

    # The text that opens code inside a literal, or nothing when the literal holds only text.
    def opener(self, prefix: str, hashes: str, quote: str) -> str:
        interpolation = self.syntax.interpolation

        if interpolation == "{":
            return "{" * (prefix.count("$") or int(not {"f", "t"}.isdisjoint(prefix.lower())))

        if self.syntax.regular_expressions:
            return interpolation if quote == "`" else ""

        if prefix in self.syntax.raw:
            return ""

        return interpolation.replace("\\", f"\\{hashes}")

    # The position of the bracket that closes the code of an interpolation.
    def code_end(self, position: int, start: int) -> int:
        depth = 0
        previous = SourceToken("newline", "")

        while position < len(self.text):
            token = self.token(position, previous, False)

            if token.kind == "mark" and token.text in CLOSING:
                if depth == 0:
                    return position

                depth -= 1
            elif token.kind == "mark" and token.text in OPENING:
                depth += 1

            position += len(token.text)
            previous = token if token.kind not in {"space", "comment", "newline"} else previous

        raise self.unreadable("text literal", start)

    def unreadable(self, subject: str, position: int) -> SemanticError:
        line = self.text.count("\n", 0, position) + 1
        return SemanticError("FORMATTING_SOURCE", f"{self.name} line {line} has a {subject} without an end, so its layout cannot change", self.span)
