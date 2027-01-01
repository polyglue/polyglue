import re

# The characters that end a line in at least one target language, and the control characters no source holds as they are.
UNPRINTABLE = re.compile("[\x00-\x1f\x7f-\x9f\u2028\u2029]")
SHORT_ESCAPES = {"\n": "\\n", "\r": "\\r", "\t": "\\t"}
INTERPOLATED_STYLES = frozenset({"dart", "kotlin"})


# A string literal of one target with its quotes, from untrusted text. Dart writes single quotes, as its style guide asks.
def string_literal(text: str, style: str) -> str:
    quote = "'" if style == "dart" else '"'
    escaped = text.replace("\\", "\\\\").replace(quote, f"\\{quote}")

    if style in INTERPOLATED_STYLES:
        escaped = escaped.replace("$", "\\$")

    return quote + UNPRINTABLE.sub(lambda found: escaped_character(found.group(), style), escaped) + quote


def escaped_character(character: str, style: str) -> str:
    unicode = f"\\u{{{ord(character):x}}}" if style == "swift" else f"\\u{ord(character):04x}"
    return SHORT_ESCAPES.get(character, unicode)
