import re
from pathlib import Path

from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.language import Language, indented
from snippets.project import Project
from snippets.scoping import Scoping
from snippets.syntax import Syntax
from snippets.toolchain import Toolchain
from snippets.unit import Unit

AWAITED = re.compile(r"\bawait\b|\basync (?:for|with)\b")


class Python(Language):
    name = "python"
    scoping = Scoping.SCRIPT
    target = "python"
    syntax = Syntax(
        imports=re.compile(r"(?:import|from)\b"),
        declarations=re.compile(r"(?:@.*\n)*(?:async\s+)?(?:class|def)\b"),
        bindings=(re.compile(r"(?:@.*\n)*(?:async\s+)?(?:class|def)\s+(\w+)"), re.compile(r"(\w+(?:,\s*\w+)*)\s*(?::[^=\n]+)?(?:=(?!=)|$)")),
        prefix=re.compile("[@#]"),
        continuation=re.compile(r"[})\]]|(?:else|elif|except|finally)\b"),
        comment=re.compile("#.*"),
        imported=lambda code: re.findall(r"\w+", re.sub(r"\w+ as ", "", code.split("import", 1)[1])),
    )

    def variable(self, name: str, kind: str) -> str:
        return f"{name}: {kind} = typing.cast({kind!r}, None)\n"

    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        # Each type has a module of its own.
        star = "".join(f"from {file.parent.name}.{file.stem} import *\n" for module in modules for file in sorted((module.output / "python" / module.settings.get("package", module.name)).glob("*.py")) if file.stem != "__init__")
        statements = unit.text(ChunkKind.STATEMENT)
        # A snippet that awaits stands for the body of a coroutine.
        body = f"async def snippet() -> None:\n{indented(statements)}" if AWAITED.search(statements) else statements
        return "\n".join(["import typing\n", star, unit.text(ChunkKind.IMPORT), unit.text(ChunkKind.DECLARATION), body])

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        failures: dict[str, str] = {}

        for project in projects:
            for unit in project.units:
                (project.folder / f"{unit.key()}.py").write_text(self.source(unit, project.imported(unit)), encoding="utf-8")

            folders = [flag for folder in [*(module.output / "python" for module in project.modules), *(module.support / "python" for module in project.modules[:1])] for flag in ("--extra-search-path", folder)] + [flag for module in project.modules for path in module.hosts for flag in ("--extra-search-path", path)]
            files = [project.folder / f"{unit.key()}.py" for unit in project.units]
            failures |= Toolchain.together(["ty", "check", "--output-format", "concise", "--project", project.folder, *folders, *files], project.folder, project.units)

        return failures
