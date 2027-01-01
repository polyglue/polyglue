import re
from pathlib import Path

from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.c_family import TYPED
from snippets.languages.language import Language, indented, interface
from snippets.project import Project
from snippets.scoping import Scoping
from snippets.syntax import Syntax
from snippets.toolchain import Toolchain
from snippets.unit import Unit

MODIFIERS = r"(?:@[\w.]+(?:\([^)]*\))?\s+)*(?:(?:public|private|protected|static|final|abstract|sealed|non-sealed|synchronized)\s+)*"
TYPE = rf"{MODIFIERS}(?:class|interface|enum|record)\s+(\w+)"
METHOD = rf"(?!(?:if|for|while|switch|return|throw|new|else|try|do)\b){MODIFIERS}(?:<[^>]+>\s+)?[\w.]+(?:<.*?>+)?(?:\[\])?\s+(\w+)\([^=;]*\)\s*(?:throws [\w., ]+)?\{{"
PACKAGES = ["java.nio.charset.StandardCharsets", "java.time.Duration", "java.time.Instant", "java.time.LocalDate", "java.time.LocalTime", "java.util.*", "java.util.concurrent.*", "java.util.concurrent.atomic.*", "java.util.function.*", "polyglue.support.*"]

# Every snippet has a package of its own, so two of them may declare the same class.
PACKAGE = re.compile(r"(?m)^package .*$")


class Java(Language):
    name = "java"
    target = "java"
    scoping = Scoping.UNIQUE
    syntax = Syntax(
        imports=re.compile(r"(?:import|package)\b"),
        declarations=re.compile(rf"(?:{TYPE})|(?:{METHOD})|private\b"),
        methods=re.compile(r"\s*(?://.*\n)*@Override\b"),
        bindings=(re.compile(TYPE), re.compile(METHOD), TYPED),
        prefix=re.compile(r"//|@\w+(?:\([^)]*\))?$"),
        continuation=re.compile(r"[})]|else\b|catch\b|finally\b"),
        imported=lambda code: [],
    )

    def variable(self, name: str, kind: str) -> str:
        return f"static {kind} {name};\n"

    # The declarations of a snippet are static members of one class, so they compile in one file and reach the variables of the context.
    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        packages = [module.settings.get("package", module.name) for module in modules]
        imports = "".join(f"import {package};\n" for package in PACKAGES if modules or package.startswith("java")) + "".join(f"import {package}.*;\n" for package in packages)
        # A snippet that shows a whole file, with its package, also shows every import it needs.
        imports = "" if PACKAGE.search(unit.text(ChunkKind.IMPORT)) else imports
        members = "\n".join(self.member(chunk.text) for chunk in unit.chunks() if chunk.kind is ChunkKind.DECLARATION)
        methods = "".join(f"static abstract class Methods{number} implements {interface(unit, modules, next(iter(chunk.names)))[1]} {{\n{indented(chunk.text)}}}\n" for number, chunk in enumerate(unit.methods()))
        statements = f"void snippet() throws Exception {{\n{indented(unit.statements('{'))}}}\n"
        return f"package snippets.{unit.key()};\n\n{imports}{PACKAGE.sub('', unit.text(ChunkKind.IMPORT))}\nfinal class Snippet {{\n{indented(members + methods + statements)}}}\n"

    @staticmethod
    def member(text: str) -> str:
        return re.sub(r"(?m)\A((?:\s*//.*\n)*)(?![^\n({=]*\bstatic\b)", r"\1static ", text, count=1)

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        failures: dict[str, str] = {}

        for project in projects:
            folders = [module.output / "java" for module in project.modules] + [module.support / folder for module in project.modules[:1] for folder in ("java", "jvm")]
            unique = list({path.relative_to(folder): path for folder in folders for path in folder.rglob("*.java")}.values()) + [path for module in project.modules for path in module.hosts]

            for unit in project.units:
                path = project.folder / "snippets" / unit.key() / "Snippet.java"
                path.parent.mkdir(parents=True)
                path.write_text(self.source(unit, project.imported(unit)), encoding="utf-8")
                unique.append(path)

            arguments = project.folder / "sources.txt"
            arguments.write_text("".join(f'"{path.as_posix()}"\n' for path in unique), encoding="utf-8")
            failures |= Toolchain.together(["javac", "--release", "17", "-proc:none", "-Xmaxerrs", "1000", "-d", project.folder / "classes", f"@{arguments}"], work, project.units)

        return failures
