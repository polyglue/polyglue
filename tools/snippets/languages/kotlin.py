import re
import shutil
from pathlib import Path

from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.language import Language, declared, indented, interface
from snippets.project import Project
from snippets.syntax import Syntax
from snippets.toolchain import Toolchain
from snippets.unit import Unit

MODIFIERS = r"(?:@[\w.]+(?:\([^)]*\))?\s+)*(?:(?:public|private|internal|data|sealed|abstract|open|enum|suspend|inline|value|override|annotation)\s+)*"
DECLARATION = rf"{MODIFIERS}(?:class|interface|object|fun|fun interface|typealias)\s+(?:<[^>]+>\s*)?(?:\w+\.)?(\w+)"

# Every snippet has a package of its own, so two of them may declare the same class.
PACKAGE = re.compile(r"(?m)^package .*$")


class Kotlin(Language):
    name = "kotlin"
    target = "kotlin"
    syntax = Syntax(
        imports=re.compile(r"(?:import|package)\b"),
        declarations=re.compile(rf"{DECLARATION}|private\s+(?:lateinit\s+)?(?:val|var)\b"),
        methods=re.compile(r"\s*(?://.*\n)*(?:\w+\s+)*override\b"),
        bindings=(re.compile(DECLARATION), re.compile(r"(?:private\s+|lateinit\s+)*(?:val|var)\s+\(?(\w+(?:,\s*\w+)*)")),
        prefix=re.compile(r"//|@\w+(?:\([^)]*\))?$"),
        continuation=re.compile(r"[})]|else\b|catch\b|finally\b"),
        imported=lambda code: [],
    )

    def __init__(self, root: Path) -> None:
        self.root = root

    def variable(self, name: str, kind: str) -> str:
        return f"val {name}: {kind} = TODO()\n"

    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        packages = [module.settings.get("package", module.name) for module in modules] + (["polyglue.support", "polyglue.support.kotlin"] if modules else [])
        imports = "".join(f"import {package}.*\n" for package in ["kotlinx.coroutines", "kotlinx.coroutines.flow", *packages])
        # A snippet that shows a whole file, with its package, also shows every import it needs.
        imports = "" if PACKAGE.search(unit.text(ChunkKind.IMPORT)) else imports
        methods = "".join(f"abstract class Methods{number} : {interface(unit, modules, next(iter(chunk.names)))[1]} {{\n{indented(chunk.text)}}}\n" for number, chunk in enumerate(unit.methods()))
        statements = f"suspend fun snippet() = kotlinx.coroutines.coroutineScope {{\n{indented(unit.statements('run {'))}}}\n"
        return f"package snippets.{unit.key()}\n\n{imports}{PACKAGE.sub('', unit.text(ChunkKind.IMPORT))}\n{unit.text(ChunkKind.DECLARATION)}\n{methods}\n{statements}"

    # One Gradle build holds one project for each environment, and each project lists the generated folders and the support folders as an app does.
    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        example = self.root / "examples/jvm"
        (work / "settings.gradle.kts").write_text((example / "settings.gradle.kts").read_text(encoding="utf-8") + "".join(f'include("{project.folder.name}")\n' for project in projects), encoding="utf-8")
        plugin = declared(r'kotlin\("jvm"\) version "[^"]+"', example / "build.gradle.kts")
        coroutines = declared(r'implementation\("[^"]+"\)', example / "build.gradle.kts")
        (work / "build.gradle.kts").write_text(f"plugins {{\n    {plugin} apply false\n}}\n", encoding="utf-8")

        for project in projects:
            kotlin = [*(module.output / "kotlin" for module in project.modules), *(module.support / "kotlin" for module in project.modules[:1])]
            java = [module.support / "jvm" for module in project.modules[:1]]
            folders = "".join(f'sourceSets.main {{ {language}.srcDir("{folder.as_posix()}") }}\n' for language, paths in (("kotlin", kotlin), ("java", java)) for folder in paths)
            script = f'plugins {{\n    kotlin("jvm")\n}}\n\ndependencies {{\n    {coroutines}\n}}\n\nkotlin {{\n    jvmToolchain(17)\n}}\n\n{folders}'
            (project.folder / "build.gradle.kts").write_text(script, encoding="utf-8")

            for path in (path for module in project.modules for path in module.hosts):
                (project.folder / "src/main/kotlin").mkdir(parents=True, exist_ok=True)
                shutil.copy(path, project.folder / "src/main/kotlin")

            for unit in project.units:
                path = project.folder / "src/main/kotlin" / f"{unit.key()}.kt"
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(self.source(unit, project.imported(unit)), encoding="utf-8")

        # The compiler runs inside the build, so no compiler daemon stays behind.
        (work / "gradle.properties").write_text("org.gradle.jvmargs=-Xmx4g\nkotlin.compiler.execution.strategy=in-process\n", encoding="utf-8")
        command: list[str | Path] = [example / "gradlew", "--no-daemon", "--continue", "--quiet", "--project-dir", work, "compileKotlin"]
        return Toolchain.together(command, work, [unit for project in projects for unit in project.units])
