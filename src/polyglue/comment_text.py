import re

CONTROL = re.compile(r"[\x00-\x08\x0e-\x1f\x7f-\x9f]")
# A backslash that ends a line, written as itself or as its trigraph, joins the next line to a C line comment.
SPLICE = re.compile(r"(?:\\|\?\?/)$")
SPLICED_STYLES = frozenset({"c", "cpp", "objc"})
# Java reads a unicode escape anywhere in a source, also inside a comment.
UNICODE_ESCAPE = re.compile(r"\\(?=u)")


# The lines of untrusted text for a comment of one target. No line can end the comment, open another one or join the next line, and a neutralized character stays readable as a character reference.
def comment_lines(text: str, style: str) -> list[str]:
    lines = [CONTROL.sub(" ", line).rstrip() for line in text.splitlines()] or [""]

    if style in SPLICED_STYLES:
        return [SPLICE.sub(lambda found: "&#92;" if found.group() == "\\" else "??&#47;", line) for line in lines]

    if style == "java":
        return [UNICODE_ESCAPE.sub("&#92;", line) for line in lines]

    # An XML comment cannot hold two hyphens in a row.
    if style == "xml":
        return [line.replace("--", "-&#45;") for line in lines]

    return lines


# A block comment also ends at the first `*/`, and Kotlin nests one at every `/*`.
def block_comment_lines(text: str, style: str) -> list[str]:
    lines = [line.replace("*/", "*\\/") for line in comment_lines(text, style)]
    return [line.replace("/*", "/&#42;") for line in lines] if style == "kotlin" else lines
