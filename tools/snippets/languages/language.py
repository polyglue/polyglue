import re
from abc import ABC, abstractmethod
from pathlib import Path

from snippets.generated_module import GeneratedModule
from snippets.project import Project
from snippets.scoping import Scoping
from snippets.snippet_error import SnippetError
from snippets.syntax import Syntax
from snippets.unit import Unit


class Language(ABC):
    """How the snippets of one language become source files and how its real toolchain checks them."""

    name: str
    target: str
    syntax: Syntax
    scoping = Scoping.NESTED

    @abstractmethod
    def variable(self, name: str, kind: str) -> str:
        """Declares a variable that a fragment uses, without a value that anything runs."""

    @abstractmethod
    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        """Turns a linked snippet into one complete source file."""

    @abstractmethod
    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        """Compiles every snippet and returns the compiler messages of each one that fails."""


def interface(unit: Unit, modules: list[GeneratedModule], method: str) -> tuple[GeneratedModule, str]:
    """Finds the interface that a method shown without its class implements."""
    found = next(((module, module.interfaces[method]) for module in modules if method in module.interfaces), None)

    if found is None:
        raise SnippetError(f"{unit.block.name()} implements {method}, which no interface of its page declares")

    return found


def declared(pattern: str, path: Path) -> str:
    """Reads the text that a pattern finds in a project file, or its first group."""
    match = re.search(pattern, path.read_text(encoding="utf-8"))

    if match is None:
        raise SnippetError(f"{path} does not declare {pattern}")

    return match.group(match.lastindex or 0)


def indented(text: str) -> str:
    return re.sub(r"(?m)^(?=.)", "    ", text)


def pascal(name: str) -> str:
    return "".join(part[:1].upper() + part[1:] for part in re.split(r"[._-]", name))


# The generator names the header of a type this way.
def hyphenated(name: str) -> str:
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "-", name).lower()
