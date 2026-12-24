import json
import re
from pathlib import Path

from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.language import Language, declared, indented, interface
from snippets.project import Project
from snippets.syntax import Syntax
from snippets.toolchain import Toolchain
from snippets.unit import Unit

TYPE = r"(?:(?:abstract|base|final|sealed|interface|mixin)\s+)*(?:class|mixin|enum|extension type|extension|typedef)\s+(\w+)"
FUNCTION = r"(?!(?:if|for|while|switch|return|await|final|var|const|try|throw)\b)[\w<>?,. ]+\s(\w+)\(.*\)\s*(?:async\*?|sync\*)?\s*(?:\{|=>)"
TYPED = r"(?!(?:return|await|throw|new)\b)[\w.]+(?:<.*?>+)?\??\s+(\w+)\s*(?:=(?!=)|;)"
OPTIONS = "analyzer:\n  errors:\n    unused_local_variable: ignore\n    unused_import: ignore\n    unused_element: ignore\n    unnecessary_import: ignore\n    duplicate_import: ignore\n    dead_code: ignore\n"


class Dart(Language):
    name = "dart"
    target = "dart"
    syntax = Syntax(
        imports=re.compile(r"(?:import|export)\b"),
        declarations=re.compile(rf"(?:{TYPE})|(?:{FUNCTION})"),
        bindings=(re.compile(TYPE), re.compile(FUNCTION), re.compile(r"(?:late\s+)?(?:final|var|const)\s+\((\w+(?:,\s*\w+)*)\)"), re.compile(r"(?:late\s+)?(?:final|var|const)\s+(?:[\w.]+(?:<.*?>+)?\??\s+)?(\w+)"), re.compile(TYPED)),
        methods=re.compile(r"\s*(?://.*\n)*@override\b"),
        prefix=re.compile(r"//|@\w+(?:\([^)]*\))?$"),
        continuation=re.compile(r"[})]|else\b|catch\b|finally\b"),
        imported=lambda code: re.findall(r"\bas (\w+);", code),
    )

    def variable(self, name: str, kind: str) -> str:
        return f"late {kind} {name};\n"

    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        own = unit.text(ChunkKind.IMPORT)
        libraries = ["dart:async", "dart:typed_data", *(self.library(module) for module in modules)]
        imports = "".join(f"import '{library}';\n" for library in libraries if f"'{library}'" not in own)
        methods = "".join(f"abstract class Methods{number} implements {interface(unit, modules, next(iter(chunk.names)))[1]} {{\n{indented(chunk.text)}}}\n" for number, chunk in enumerate(unit.methods()))
        statements = f"Future<void> snippet() async {{\n{indented(unit.statements('{'))}}}\n"
        return f"{imports}{own}\n{unit.text(ChunkKind.DECLARATION)}\n{methods}\n{statements}"

    @staticmethod
    def package(folder: Path) -> str:
        return declared(r"(?m)^name: (\w+)", folder / "pubspec.yaml")

    def library(self, module: GeneratedModule) -> str:
        return f"package:{self.package(module.output / 'dart')}/{next((module.output / 'dart/lib').glob('*.dart')).name}"

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        failures: dict[str, str] = {}

        for project in projects:
            app = project.folder / "app"
            (app / "lib").mkdir(parents=True)
            packages = {self.package(module.output / "dart"): {"path": (module.output / "dart").as_posix()} for module in project.modules} | {self.package(host): {"path": host.as_posix()} for module in project.modules for host in module.hosts}
            (app / "pubspec.yaml").write_text(json.dumps({"name": "snippets", "publish_to": "none", "environment": {"sdk": ">=3.14.0 <4.0.0"}, "dependencies": packages}), encoding="utf-8")
            (app / "analysis_options.yaml").write_text(OPTIONS, encoding="utf-8")

            for unit in project.units:
                (app / "lib" / f"{unit.key()}.dart").write_text(self.source(unit, project.imported(unit)), encoding="utf-8")

            Toolchain.require(["dart", "pub", "get", "--offline"], app)
            failures |= Toolchain.together(["dart", "analyze"], app, project.units)

        return failures
