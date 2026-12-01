from collections.abc import Mapping
from dataclasses import dataclass

from polyglue.native_note import NativeNote

# Each target's documentation comment: `///` lines where the toolchain reads them, and a block comment for KDoc and JSDoc.
LINE_STYLES = frozenset({"c", "cpp", "swift", "objc", "dart"})
BLOCK_STYLES = frozenset({"kotlin", "typescript"})


# Renders the documentation and deprecation of a declaration in one target's syntax. A note is keyed by the C names of its declaration and member.
@dataclass(frozen=True, slots=True)
class NoteRenderer:
    notes: Mapping[str, NativeNote]
    style: str

    @property
    def deprecates(self) -> bool:
        return any(note.deprecated is not None for note in self.notes.values())

    def doc(self, key: str, indent: str = "") -> str:
        note = self.notes.get(key)

        if note is None:
            return ""

        lines = [documentation_text(line) for line in note.documentation]

        # C and Objective-C share the C header with every target's glue, which would report its own uses, so their documentation records the deprecation instead of an attribute. JSDoc marks it with a tag.
        if note.deprecated is not None and self.style in {"c", "objc", "typescript"}:
            lines.append(f"@deprecated {note.deprecated}")

        if not lines:
            return ""

        if self.style in LINE_STYLES:
            return "".join(f"{indent}/// {line}".rstrip() + "\n" for line in lines)

        # A block comment ends at the first `*/`, so a documentation line that contains one is split before it can close the comment.
        body = "".join(f"{indent} * {line.replace('*/', '*\\/')}".rstrip() + "\n" for line in lines)
        return f"{indent}/**\n{body}{indent} */\n"

    def deprecated(self, key: str, indent: str = "") -> str:
        note = self.notes.get(key)

        if note is None or note.deprecated is None:
            return ""

        message = note.deprecated

        if self.style == "cpp":
            return f'[[deprecated("{escape(message)}")]] '

        if self.style == "swift":
            return f'{indent}@available(*, deprecated, message: "{escape(message)}")\n'

        if self.style == "kotlin":
            return f'{indent}@Deprecated("{escape(message).replace("$", "\\$")}")\n'

        if self.style == "dart":
            text = message.replace("\\", "\\\\").replace("'", "\\'").replace("$", "\\$")
            return f"{indent}@Deprecated('{text}')\n"

        return ""


def escape(message: str) -> str:
    return message.replace("\\", "\\\\").replace('"', '\\"')


# The parser keeps each documentation comment with its `///` marker, so only the text after it is rendered.
def documentation_text(line: str) -> str:
    text = line.removeprefix("///")
    return text.removeprefix(" ").rstrip()
