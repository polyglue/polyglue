from collections.abc import Iterable, Mapping
from dataclasses import dataclass, field

from polyglue.apple_availability import widest_requirement
from polyglue.comment_text import block_comment_lines, comment_lines, docstring_lines
from polyglue.declared_availability import DeclaredAvailability
from polyglue.native_note import NativeNote
from polyglue.native_type import NativeType
from polyglue.string_literal import string_literal

# Each target's documentation comment: `///` lines where the toolchain reads them, and a block comment for KDoc and JSDoc.
LINE_STYLES = frozenset({"c", "cpp", "swift", "objc", "dart"})
HASH_STYLES = frozenset({"python"})
BLOCK_STYLES = frozenset({"java", "kotlin", "typescript"})
SWIFT_PLATFORMS = {"ios": "iOS", "macos": "macOS", "tvos": "tvOS", "watchos": "watchOS", "visionos": "visionOS", "catalyst": "macCatalyst"}
OBJC_PLATFORMS = {"ios": "ios", "macos": "macos", "tvos": "tvos", "watchos": "watchos", "visionos": "visionos", "catalyst": "macCatalyst"}

# The platforms each compiler restricts like iOS when a declaration omits them, with their first versions.
SWIFT_INFERRED = {"visionos": "1.0"}
CLANG_INFERRED = {"tvos": "9.0", "visionos": "1.0", "watchos": "2.0"}


# Renders the documentation and deprecation of a declaration in one target's syntax. A note is keyed by the C names of its declaration and member.
@dataclass(frozen=True, slots=True)
class NoteRenderer:
    notes: Mapping[str, NativeNote]
    style: str
    # The Apple versions each declaration and operation needs, by C name.
    versions: Mapping[str, dict[str, str]] = field(default_factory=dict)

    @property
    def deprecates(self) -> bool:
        return any(note.deprecated is not None for note in self.notes.values())

    def doc(self, key: str, indent: str = "") -> str:
        note = self.notes.get(key)

        if note is None:
            return ""

        texts = [documentation_text(line) for line in note.documentation]

        # The generated code behind a C or Objective-C header uses its declarations and would report its own uses, so their documentation records the deprecation instead of an attribute. JSDoc marks it with a tag.
        if note.deprecated is not None and self.style in {"c", "java", "objc", "typescript"}:
            texts.append(f"@deprecated {note.deprecated}")

        if not texts:
            return ""

        encode = block_comment_lines if self.style in BLOCK_STYLES else comment_lines
        lines = [line for text in texts for line in encode(text, self.style)]

        # C# reads XML documentation comments, so the text is escaped and wrapped in a summary element.
        if self.style == "csharp":
            if len(lines) == 1:
                return f"{indent}/// <summary>{xml_text(lines[0])}</summary>\n"

            body = "".join(f"{indent}/// {xml_text(line)}".rstrip() + "\n" for line in lines)
            return f"{indent}/// <summary>\n{body}{indent}/// </summary>\n"

        if self.style in LINE_STYLES:
            return "".join(f"{indent}/// {line}".rstrip() + "\n" for line in lines)

        if self.style in HASH_STYLES:
            return "".join(f"{indent}# {line}".rstrip() + "\n" for line in lines)

        if len(lines) == 1:
            return f"{indent}/** {lines[0]} */\n"

        body = "".join(f"{indent} * {line}".rstrip() + "\n" for line in lines)
        return f"{indent}/**\n{body}{indent} */\n"

    # The docstring of a Python class or function, which help() and editors read.
    def docstring(self, key: str, indent: str) -> str:
        note = self.notes.get(key)
        text = "\n".join(documentation_text(line) for line in note.documentation) if note is not None else ""
        return "".join(f"{indent}{line}".rstrip() + "\n" for line in docstring_lines(text)) if text.strip() else ""

    # The documentation of a parameter, which a C# record writes for its properties before its own line.
    def parameter(self, key: str, name: str) -> str:
        note = self.notes.get(key)
        text = " ".join(line for text in (note.documentation if note is not None else ()) for line in comment_lines(documentation_text(text), self.style))
        return f'/// <param name="{name}">{xml_text(text)}</param>\n' if text else ""

    # The versions a generated declaration needs for the types, interfaces and operations it names. A type stands for every declaration it reaches.
    def needed(self, used: Iterable[NativeType | str]) -> dict[str, str]:
        needed: dict[str, str] = {}

        for name in (name for item in used for name in ([item] if isinstance(item, str) else DeclaredAvailability.referenced(item))):
            needed = widest_requirement(needed, self.versions.get(name, {}))

        return needed

    # Swift names the platforms in its own spelling, and Objective-C uses the API_AVAILABLE macro.
    def available(self, *used: NativeType | str, indent: str = "") -> str:
        if self.style != "swift":
            attribute = self.attribute(*used)
            return f"{indent}{attribute.rstrip()}\n" if attribute else ""

        needed = self.needed(used)
        return f"{indent}@available({system_condition(stated_versions(needed, SWIFT_INFERRED))})\n" if needed else ""

    # The Objective-C availability macro with a trailing space, which goes after a method's selector and before a function's declaration.
    def attribute(self, *used: NativeType | str) -> str:
        needed = self.needed(used)

        if not needed:
            return ""

        stated = stated_versions(needed, CLANG_INFERRED)
        platforms = ", ".join(f"{OBJC_PLATFORMS[platform]}({version})" for platform, version in sorted(stated.items()))
        return f"API_AVAILABLE({platforms}) "

    # Code of a wider declaration checks the running system before it uses a narrower one.
    def guard(self, container: str, *used: NativeType | str) -> str:
        needed = self.needed((container, *used))
        return "" if needed == self.needed((container,)) else system_condition(needed)

    def deprecated(self, key: str, indent: str = "") -> str:
        note = self.notes.get(key)

        if note is None or note.deprecated is None:
            return ""

        message = string_literal(note.deprecated, self.style)

        if self.style == "cpp":
            return f"[[deprecated({message})]] "

        if self.style == "swift":
            return f"{indent}@available(*, deprecated, message: {message})\n"

        if self.style == "csharp":
            return f"{indent}[Obsolete({message})]\n"

        if self.style == "kotlin":
            return f"{indent}@Deprecated({message})\n"

        # Java's annotation takes no message, so the documentation tag carries it.
        if self.style == "java":
            return f"{indent}@java.lang.Deprecated\n"

        if self.style == "dart":
            return f"{indent}@Deprecated({message})\n"

        # warnings.deprecated only exists from Python 3.13, so the support runtime provides the decorator for every supported version.
        if self.style == "python":
            return f"{indent}@deprecated({message})\n"

        return ""


# An omitted platform is unrestricted, so a declaration that names iOS also names the platforms the compiler would restrict with it.
def stated_versions(needed: Mapping[str, str], inferred: Mapping[str, str]) -> dict[str, str]:
    return {**inferred, **needed} if "ios" in needed else dict(needed)


# The platforms and versions of an availability check, which any other platform passes.
def system_condition(needed: Mapping[str, str]) -> str:
    return ", ".join(f"{SWIFT_PLATFORMS[platform]} {version}" for platform, version in sorted(needed.items())) + ", *"


def xml_text(line: str) -> str:
    return line.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


# The parser keeps each documentation comment with its `///` marker, so only the text after it is rendered.
def documentation_text(line: str) -> str:
    text = line.removeprefix("///")
    return text.removeprefix(" ").rstrip()
