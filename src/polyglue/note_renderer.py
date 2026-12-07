from collections.abc import Mapping
from dataclasses import dataclass

from polyglue.native_note import NativeNote

# Each target's documentation comment: `///` lines where the toolchain reads them, and a block comment for KDoc and JSDoc.
LINE_STYLES = frozenset({"c", "cpp", "swift", "objc", "dart"})
HASH_STYLES = frozenset({"python"})
BLOCK_STYLES = frozenset({"java", "kotlin", "typescript"})
SWIFT_PLATFORMS = {"ios": "iOS", "macos": "macOS", "tvos": "tvOS", "watchos": "watchOS", "visionos": "visionOS", "catalyst": "macCatalyst"}
OBJC_PLATFORMS = {"ios": "ios", "macos": "macos", "tvos": "tvos", "watchos": "watchos", "visionos": "visionos", "catalyst": "macCatalyst"}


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
        if note.deprecated is not None and self.style in {"c", "java", "objc", "typescript"}:
            lines.append(f"@deprecated {note.deprecated}")

        if not lines:
            return ""

        # C# reads XML documentation comments, so the text is escaped and wrapped in a summary element.
        if self.style == "csharp":
            body = "".join(f"{indent}/// {xml_text(line)}".rstrip() + "\n" for line in lines)
            return f"{indent}/// <summary>\n{body}{indent}/// </summary>\n"

        if self.style in LINE_STYLES:
            return "".join(f"{indent}/// {line}".rstrip() + "\n" for line in lines)

        if self.style in HASH_STYLES:
            return "".join(f"{indent}# {line}".rstrip() + "\n" for line in lines)

        # A block comment ends at the first `*/`, so a documentation line that contains one is split before it can close the comment.
        body = "".join(f"{indent} * {line.replace('*/', '*\\/')}".rstrip() + "\n" for line in lines)
        return f"{indent}/**\n{body}{indent} */\n"

    # Swift names the platforms in its own spelling, and Objective-C uses the API_AVAILABLE macro.
    def available(self, key: str, indent: str = "") -> str:
        note = self.notes.get(key)

        if note is None or not note.availability:
            return ""

        if self.style == "swift":
            platforms = ", ".join(f"{SWIFT_PLATFORMS[platform]} {version}" for platform, version in note.availability)
            return f"{indent}@available({platforms}, *)\n"

        return f"{indent}{self.attribute(key).rstrip()}\n"

    # The Objective-C availability macro with a trailing space, which goes after a method's selector and before a function's declaration.
    def attribute(self, key: str) -> str:
        note = self.notes.get(key)

        if note is None or not note.availability:
            return ""

        platforms = ", ".join(f"{OBJC_PLATFORMS[platform]}({version})" for platform, version in note.availability)
        return f"API_AVAILABLE({platforms}) "

    # A member narrower than its interface checks the running system before it enters the implementation.
    def guard(self, key: str) -> str:
        note = self.notes.get(key)

        if note is None or not note.conditional:
            return ""

        return ", ".join(f"{SWIFT_PLATFORMS[platform]} {version}" for platform, version in note.availability) + ", *"

    def deprecated(self, key: str, indent: str = "") -> str:
        note = self.notes.get(key)

        if note is None or note.deprecated is None:
            return ""

        message = note.deprecated

        if self.style == "cpp":
            return f'[[deprecated("{escape(message)}")]] '

        if self.style == "swift":
            return f'{indent}@available(*, deprecated, message: "{escape(message)}")\n'

        if self.style == "csharp":
            return f'{indent}[global::System.Obsolete("{escape(message)}")]\n'

        if self.style == "kotlin":
            return f'{indent}@Deprecated("{escape(message).replace("$", "\\$")}")\n'

        # Java's annotation takes no message, so the documentation tag carries it.
        if self.style == "java":
            return f"{indent}@java.lang.Deprecated\n"

        if self.style == "dart":
            text = message.replace("\\", "\\\\").replace("'", "\\'").replace("$", "\\$")
            return f"{indent}@Deprecated('{text}')\n"

        # warnings.deprecated only exists from Python 3.13, so the support runtime provides the decorator for every supported version.
        if self.style == "python":
            return f'{indent}@polyglue_deprecation.deprecated("{escape(message)}")\n'

        return ""


def xml_text(line: str) -> str:
    return line.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def escape(message: str) -> str:
    return message.replace("\\", "\\\\").replace('"', '\\"')


# The parser keeps each documentation comment with its `///` marker, so only the text after it is rendered.
def documentation_text(line: str) -> str:
    text = line.removeprefix("///")
    return text.removeprefix(" ").rstrip()
