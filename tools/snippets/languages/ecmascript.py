import json
import re
import shutil
from pathlib import Path
from typing import ClassVar

from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.language import Language
from snippets.project import Project
from snippets.scoping import Scoping
from snippets.snippet_error import SnippetError
from snippets.syntax import Syntax
from snippets.toolchain import Toolchain
from snippets.unit import Unit

DECLARATION = r"(?:export\s+)?(?:async\s+)?(?:abstract\s+)?(?:class|function\*?|interface|type|enum)\s+(\w+)"
EXPORTED = re.compile(r"(?m)^export (?:\{ \w+ as |(?:abstract )?(?:const|class|interface|type) )(\w+)")
PATH = re.compile(r"""(from\s+|import\s+|import\()(["'])([^"']+)\2""")


def imported(code: str) -> list[str]:
    return re.findall(r"\w+", re.sub(r"\w+ as ", "", code.split(" from ")[0]))[1:]


class Ecmascript(Language):
    """JavaScript and TypeScript, which the TypeScript compiler checks against the generated declarations."""

    scoping = Scoping.SCRIPT
    target = "wasm"
    suffix: str
    options: ClassVar[dict[str, bool]]
    syntax = Syntax(
        imports=re.compile(r"import\s+(?:[\w{*]|[\"'])"),
        declarations=re.compile(DECLARATION),
        bindings=(re.compile(DECLARATION), re.compile(r"(?:declare\s+)?(?:const|let|var)\s+[\[{]?\s*(\w+(?:,\s*\w+)*)")),
        prefix=re.compile(r"//|/\*\*.*\*/$"),
        continuation=re.compile(r"[})\]]|(?:else|catch|finally)\b"),
        # The check imports the generated names of a snippet itself, so another snippet never takes a generated import from it.
        imported=lambda code: [] if re.search(r"""["'][.@]""", code) else imported(code),
    )

    def __init__(self, root: Path) -> None:
        self.compiler = root / "examples/wasm/node_modules/.bin/tsc"

    @staticmethod
    def declarations(module: GeneratedModule) -> Path:
        return next((module.output / "js").glob("*.d.mts"))

    # The descriptors name a host file by its path from the generated script, in a folder of the module that has the name it has in its example.
    @staticmethod
    def host_folder(module: GeneratedModule, host: Path) -> Path:
        return module.output.parent / host.parent.name

    # A snippet names the generated file where its app keeps it, and the check maps the file name to the generated module.
    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        declared = [*(module.support / "wasm/polyglue.d.mts" for module in modules[:1]), *(path for module in modules for path in [self.declarations(module), *(self.host_folder(module, host) / host.name for host in module.hosts if host.name.endswith(".d.mts"))])]
        files = {path.name.removesuffix(".d.mts"): path.with_name(path.name.replace(".d.mts", ".mjs")) for path in declared}
        text = "\n".join([unit.text(ChunkKind.IMPORT), unit.text(ChunkKind.DECLARATION), unit.statements("{")])
        known = {name for chunk in unit.chunks() for name in chunk.names} | {name for chunk in unit.chunks() if chunk.kind is ChunkKind.IMPORT for name in imported(chunk.text)}
        imports = []

        for path in files.values():
            names = sorted((set(EXPORTED.findall(path.with_suffix("").with_suffix(".d.mts").read_text(encoding="utf-8"))) & {name for chunk in unit.chunks() for name in chunk.uses}) - known)
            known |= set(names)
            imports.append(f'import {{ {", ".join(names)} }} from "{path.as_posix()}";\n')

        def resolved(match: re.Match[str]) -> str:
            stem = match.group(3).rsplit("/", 1)[-1].removesuffix(".mjs")
            generated = files.get(stem) if match.group(3).startswith((".", "@")) else None
            return f"{match.group(1)}{match.group(2)}{generated.as_posix() if generated is not None else match.group(3)}{match.group(2)}"

        return "".join(imports) + PATH.sub(resolved, text)

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        if not self.compiler.exists():
            raise SnippetError("Run npm ci --prefix examples/wasm first, because the snippets need its TypeScript compiler")

        for project in projects:
            for module in project.modules:
                for host in module.hosts:
                    folder = self.host_folder(module, host)
                    folder.mkdir(exist_ok=True)
                    shutil.copy(host, folder)

            for unit in project.units:
                (project.folder / f"{unit.key()}{self.suffix}").write_text(self.source(unit, project.imported(unit)), encoding="utf-8")

        files = [(project.folder / f"{unit.key()}{self.suffix}").as_posix() for project in projects for unit in project.units]
        options = {"noEmit": True, "strict": True, "target": "ES2022", "lib": ["ES2024", "ESNext.Disposable", "DOM", "DOM.Iterable"], "module": "NodeNext", "types": [], **self.options}
        (work / "tsconfig.json").write_text(json.dumps({"compilerOptions": options, "files": files}), encoding="utf-8")
        return Toolchain.together([self.compiler, "--pretty", "false", "--project", work / "tsconfig.json"], work, [unit for project in projects for unit in project.units])
