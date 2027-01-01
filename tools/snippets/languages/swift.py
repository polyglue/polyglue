import json
import platform
import re
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.language import Language, indented, pascal
from snippets.project import Project
from snippets.syntax import Syntax
from snippets.toolchain import Toolchain
from snippets.unit import Unit

MODIFIERS = r"(?:@\w+(?:\([^)]*\))?\s+)*(?:(?:public|private|internal|final|nonisolated|open|indirect|fileprivate|package)\s+)*"
PLACEHOLDER = "func polyglueSnippetValue<Value>() -> Value {\n    fatalError()\n}\n"


class Swift(Language):
    name = "swift"
    target = "swift"
    syntax = Syntax(
        imports=re.compile(r"(?:@\w+ )?import\b"),
        declarations=re.compile(rf"{MODIFIERS}(?:class|struct|enum|protocol|extension|actor|func|typealias)\b"),
        bindings=(re.compile(rf"{MODIFIERS}(?:class|struct|enum|protocol|actor|func|typealias)\s+(\w+)"), re.compile(r"(?:nonisolated\(unsafe\)\s+|async\s+|weak\s+)*(?:let|var)\s+\(?(\w+(?:,\s*\w+)*)")),
        prefix=re.compile(r"//|@\w+(?:\([^)]*\))?$"),
        continuation=re.compile(r"[})]|else\b|#(?:endif|else)"),
        opening=re.compile("^#if"),
        closing=re.compile("^#endif"),
        imported=lambda code: [],
    )

    def variable(self, name: str, kind: str) -> str:
        return f"nonisolated(unsafe) var {name}: {kind} = polyglueSnippetValue()\n"

    # The module with the shared types of the support.
    support = "PolyGlue"

    def module(self, module: GeneratedModule) -> str:
        declared = re.search(r"^module (\w+)C \{$", (module.output / "c/module.modulemap").read_text(encoding="utf-8"), re.MULTILINE)
        assert declared is not None
        return declared.group(1)

    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        support = f"import {self.support}\n" if modules else ""
        imports = "import Foundation\n" + support + "".join(f"import {name}\n" for module in modules for name in [*(path.name for path in module.hosts if path.is_dir()), self.module(module)])
        statements = unit.statements("do {")

        # A snippet that ends with a function shows members of a type, so its variables stand beside its functions.
        body = statements if unit.own[-1].kind is ChunkKind.DECLARATION else f"func polyglueSnippet() async throws {{\n{indented(statements)}}}\n"
        return imports + unit.text(ChunkKind.IMPORT) + "\n" + PLACEHOLDER + "\n" + unit.text(ChunkKind.DECLARATION) + "\n" + body

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        with ThreadPoolExecutor() as pool:
            list(pool.map(lambda project: self.build(project, work), projects))

        commands = []

        for project in projects:
            for unit in project.units:
                path = project.folder / f"{unit.key()}.swift"
                path.write_text(self.source(unit, project.imported(unit)), encoding="utf-8")
                tools = re.match(r"// swift-tools-version: ([\d.]+)", unit.block.text)
                manifest = ["-I", self.manifests(), "-package-description-version", tools.group(1)] if tools is not None else []
                commands.append((unit, [*self.compiler(project, work), *manifest, "-parse-as-library", "-typecheck", path]))

        return Toolchain.each(commands, work)

    # The folder with the module that a Package.swift file imports.
    @staticmethod
    def manifests() -> Path:
        details = json.loads(Toolchain.require(["swiftc", "-print-target-info"], Path.cwd()))
        return Path(details["paths"]["runtimeResourcePath"]) / "pm/ManifestAPI"

    def compiler(self, project: Project, work: Path) -> list[str | Path]:
        headers = [flag for module in project.modules[:1] for flag in ("-Xcc", f"-I{module.support / 'c/include'}")]
        folders = [flag for module in project.modules for flag in ("-I", module.output / "c")]
        # The generated package supports macOS 12, so a page never uses what only a newer system has.
        return ["swiftc", "-target", f"{platform.machine()}-apple-macosx12.0", "-swift-version", "6", "-suppress-warnings", "-module-cache-path", work / "cache", "-I", project.folder / "modules", *headers, *folders]

    # A module compiles after the modules it imports, and the generator lists them in that order.
    def build(self, project: Project, work: Path) -> None:
        modules = project.folder / "modules"
        modules.mkdir()

        if not project.modules:
            return

        support = sorted((project.modules[0].support / "swift").rglob("*.swift"))
        self.emit(project, work, "PolyGlue", support)

        for module in project.modules:
            # A host folder is a module of the app, and a host file is an adapter that compiles inside the generated module.
            for folder in (path for path in module.hosts if path.is_dir()):
                self.emit(project, work, folder.name, sorted(folder.glob("*.swift")))

            adapters = [path for path in module.hosts if path.is_file()]
            self.emit(project, work, self.module(module), adapters + sorted(path for path in (module.output / "swift").rglob("*.swift") if path.parent.name != "implementations"))

    def emit(self, project: Project, work: Path, name: str, sources: list[Path]) -> None:
        Toolchain.require([*self.compiler(project, work), "-package-name", "PolyGlue", "-parse-as-library", "-module-name", pascal(name), "-emit-module", "-emit-module-path", project.folder / "modules" / f"{name}.swiftmodule", *sources], work)
