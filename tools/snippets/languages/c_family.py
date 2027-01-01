import re
from pathlib import Path

from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.language import Language, indented
from snippets.project import Project
from snippets.toolchain import Toolchain
from snippets.unit import Unit

TYPED = re.compile(r"(?:(?:static|const|constexpr|extern|final|using|await|__block|__weak)\s+)*(?!(?:return|co_await|co_return|await|throw|delete|new|using|typedef|else|goto)\b)[\w.]*(?:::[\w.]+)*(?<=\w)(?:<.*?>+)?(?:\[\]|\?)?[\s*&]+\[?(\w+(?:,\s*\w+)*)\]?\s*(?:=(?!=)|;|\{|\(|\[)")
DECLARED = r"(?:(?:final|static|typedef)\s+)*(?:class|struct|enum(?:\s+class)?|namespace|union)\s+(?:\[\[.*?\]\]\s*)?(\w+)"
FUNCTION = r"(?!(?:if|for|while|switch|return|co_await|co_return|else|do|try|throw)\b)[\w:<>,&*\s\[\]]*?[\s*&]([\w:~]+)\s*\([^=;]*\)[^;=]*\{"


class CFamily(Language):
    """The languages that Clang checks one file at a time."""

    suffix: str
    extension: str
    flags: tuple[str, ...]
    includes = ""

    def __init__(self, compiler: str) -> None:
        self.compiler = compiler

    def variable(self, name: str, kind: str) -> str:
        return f"extern {kind} {name};\n"

    def folders(self, module: GeneratedModule) -> list[Path]:
        return [*(module.output / folder for folder in ("c", "cpp")), *(module.support / folder / "include" for folder in ("c", "cpp")), *module.hosts]

    def header(self, module: GeneratedModule) -> str:
        root = module.output / {".h": "c", ".hpp": "cpp"}[self.extension]
        folder = root / module.name.replace(".", "/").replace("_", "-")
        return "".join(f"#include <{path.relative_to(root).as_posix()}>\n" for path in sorted(folder.glob(f"*{self.extension}")))

    def wrapped(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        return ""

    def function(self, statements: str) -> str:
        return f"void polyglue_snippet(void);\n\nvoid polyglue_snippet(void) {{\n{indented(statements)}}}\n"

    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        statements = unit.statements("{")
        body = self.function(statements) if statements.strip() else ""
        return self.includes + "".join(self.header(module) for module in modules) + unit.text(ChunkKind.IMPORT) + "\n" + unit.text(ChunkKind.DECLARATION) + "\n" + self.wrapped(unit, modules) + body

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        commands = []

        for project in projects:
            folders = [flag for module in project.modules for folder in self.folders(module) for flag in ("-I", folder)]

            for unit in project.units:
                path = project.folder / f"{unit.key()}{self.suffix}"
                path.write_text(self.source(unit, project.imported(unit)), encoding="utf-8")
                commands.append((unit, [self.compiler, *self.flags, "-fsyntax-only", *folders, path]))

        return Toolchain.each(commands, work)
