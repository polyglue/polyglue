from dataclasses import dataclass, field
from pathlib import Path

import yaml

from snippets.code_context import CodeContext
from snippets.scope import Scope
from snippets.snippet_error import SnippetError

SCOPE_KEYS = {"module": str, "targets": dict, "modules": dict, "idl": str, "idl_files": list, "external_types": list, "hosts": dict, "code": dict}
CODE_KEYS = {"variables": dict, "source": str}


@dataclass(frozen=True, slots=True)
class PageContext:
    """The reviewed context file of one page: what its fragments use, and the snippets that cannot compile with the reason of each."""

    page: Scope = field(default_factory=Scope)
    sections: dict[str, Scope] = field(default_factory=dict)
    excluded: dict[str, dict[str, str]] = field(default_factory=dict)
    # The titles of IDL blocks that show another way to write a declaration, which the blocks after them do not use.
    asides: list[str] = field(default_factory=list)
    # The names that files of the app declare, so a snippet never takes them from other blocks.
    provided: list[str] = field(default_factory=list)
    # The check that a language uses on this page instead of its own, such as Swift code that imports the Objective-C bindings.
    dialects: dict[str, str] = field(default_factory=dict)
    # The titles of the blocks of each language that are files of the app the generated code needs, so they compile without that code.
    standalone: dict[str, list[str]] = field(default_factory=dict)

    @classmethod
    def load(cls, path: Path) -> "PageContext":
        if not path.exists():
            return cls()

        document = yaml.safe_load(path.read_text(encoding="utf-8"))
        checked(path, document, SCOPE_KEYS | {"sections": dict, "excluded": dict, "asides": list, "provided": list, "standalone": dict, "dialects": dict})
        sections = {heading: scope(path, section) for heading, section in document.get("sections", {}).items()}
        excluded = document.get("excluded", {})

        for language, reasons in excluded.items():
            checked(path, reasons, dict.fromkeys(reasons, str))

            if not all(reason.strip() for reason in reasons.values()):
                raise SnippetError(f"{path}: Every excluded {language} snippet needs a reason")

        return cls(scope(path, {key: value for key, value in document.items() if key in SCOPE_KEYS}), sections, excluded, document.get("asides", []), document.get("provided", []), document.get("dialects", {}), document.get("standalone", {}))


def scope(path: Path, values: dict) -> Scope:
    checked(path, values, SCOPE_KEYS)
    code = {}

    for language, context in values.get("code", {}).items():
        checked(path, context, CODE_KEYS)
        code[language] = CodeContext(**context)

    return Scope(**{**values, "code": code})


def checked(path: Path, values: object, keys: dict[str, type]) -> None:
    if not isinstance(values, dict):
        raise SnippetError(f"{path}: Expected a mapping, found {values!r}")

    for key, value in values.items():
        if key not in keys or not isinstance(value, keys[key]):
            raise SnippetError(f"{path}: The key {key} is unknown or holds the wrong type")
