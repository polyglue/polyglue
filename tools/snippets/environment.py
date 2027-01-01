import json
import re
import shutil
from dataclasses import dataclass
from pathlib import Path

import yaml

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from snippets.generated_module import GeneratedModule
from snippets.snippet_error import SnippetError

NAMED_CLASSES = {"java": "java", "kotlin": "kotlin", "dart": "dart", "wasm": "javascript", "csharp": "csharp"}
# The marker of each target that has another name in the IDL.
MARKERS = {"wasm": "js"}
IMPORT = re.compile(r"(?m)^import (\w+)")
INTERFACE = re.compile(r"(?m)^(?:private |public )?interface (\w+)([^{]*)\{([^}]*)\}")
OPERATION = re.compile(r"(?m)(?:^|;)\s*(?:static )?(?:async )?(\w+)\(")


# The generated code of these targets creates the class an annotation names, so it only compiles inside the app that defines the class. The snippets show such classes one at a time, and the interface they implement still checks each of them.
def compilable(idl: str, target: str) -> str:
    return re.sub(rf"(?m)^@{NAMED_CLASSES[target]}\.implementation\(.*\)$", "", idl) if target in NAMED_CLASSES else idl


# Puts each module after the modules it imports, which is the order a compiler needs.
def ordered(modules: tuple[tuple[str, ...], ...], folder: Path) -> list[tuple[str, ...]]:
    imported = {module: set(IMPORT.findall("\n".join(path.read_text(encoding="utf-8") for path in (folder / module[-1]).glob("*.idl")))) for module in modules}
    return sorted(modules, key=lambda module: (sum(other[0] in imported[module] for other in modules), module))


@dataclass(frozen=True, slots=True)
class Environment:
    """One PolyGlue project that some snippets compile against. Each module has its IDL or the configuration of an example, and its target settings."""

    # The modules as canonical JSON, so equal projects are generated once.
    modules: str

    @classmethod
    def of(cls, modules: dict[str, dict]) -> "Environment":
        return cls(json.dumps(modules, sort_keys=True))

    def write(self, root: Path, folder: Path, target: str) -> Path:
        folder.mkdir(parents=True)
        paths = [self.write_module(root, folder, target, name, module) for name, module in json.loads(self.modules).items()]
        project = folder / "polyglue.yaml"
        project.write_text(yaml.safe_dump({"project": {"name": "snippets"}, "modules": paths}), encoding="utf-8")
        return project

    def write_module(self, root: Path, folder: Path, target: str, name: str, module: dict) -> str:
        source = folder / name
        source.mkdir()
        document: dict = {"module": {"name": name}, "sources": [f"{name}.idl"]}

        if "config" in module:
            origin = root / module["config"]
            document = yaml.safe_load(origin.read_text(encoding="utf-8"))
            settings = document["targets"]

            # The code generated beside the module also holds YAML files, which are no source of it.
            for path in (path for path in origin.parent.rglob("*") if path.suffix in (".idl", ".yaml") and path != origin and "generated" not in path.relative_to(origin.parent).parts):
                copy = source / path.relative_to(origin.parent)
                copy.parent.mkdir(parents=True, exist_ok=True)
                copy.write_text(compilable(path.read_text(encoding="utf-8"), target), encoding="utf-8")
        else:
            settings = {}
            (source / f"{name}.idl").write_text(compilable(module["idl"], target), encoding="utf-8")

        # The descriptors keep their file names, so the types of one module never share a name.
        for path in map(Path, module.get("external_types", [])):
            shutil.copy(root / path, source / path.name)
            document.setdefault("external_types", []).append(path.name)

        # The generated Dart package depends on the app package that holds its host types, which must not name another copy of the generated package.
        for path in map(Path, module.get("hosts", {}).get("dart", []) if target == "dart" else []):
            shutil.copytree(root / path / "lib", source / path.name / "lib")
            pubspec = yaml.safe_load((root / path / "pubspec.yaml").read_text(encoding="utf-8"))
            (source / path.name / "pubspec.yaml").write_text(yaml.safe_dump({key: value for key, value in pubspec.items() if key != "dependencies"}), encoding="utf-8")

        imported = {name for name in IMPORT.findall(module.get("idl", "")) if name in json.loads(self.modules)}

        if imported:
            document["dependencies"] = {name: {"path": f"../{name}/module.yaml"} for name in sorted(imported)}

        # Every bridge reads the C++ settings of the modules it includes, so they stay next to those of the generated target.
        settings = settings | module.get("targets", {})
        document["targets"] = {name: settings.get(name) or {} for name in ("cpp", target)}
        (source / "module.yaml").write_text(yaml.safe_dump(document), encoding="utf-8")
        return f"{name}/module.yaml"

    # An interface that the target implements wins over one it only calls.
    @staticmethod
    def interfaces(folder: Path, target: str) -> dict[str, str]:
        text = "\n".join(path.read_text(encoding="utf-8") for path in sorted(folder.glob("*.idl")))
        marker = MARKERS.get(target, target)
        found = sorted(INTERFACE.findall(text), key=lambda interface: "+" not in interface[1] or f"+{marker} " in interface[1])
        return {operation: name for name, _, body in found for operation in OPERATION.findall(body)}

    def generate(self, root: Path, folder: Path, target: str) -> list[GeneratedModule]:
        compiler = Compiler.from_file(self.write(root, folder, target))
        generated = []

        try:
            support, _ = compiler.copy_support()

            for module in ordered(compiler.modules(), folder):
                output = compiler.output_folder(target, module)
                compiler.generate(target, output, module=module)
                settings = yaml.safe_load((folder / module[-1] / "module.yaml").read_text(encoding="utf-8"))["targets"][target]
                hosts = [root / path for path in json.loads(self.modules)[module[-1]].get("hosts", {}).get(target, [])]
                hosts = [folder / module[-1] / host.name for host in hosts] if target == "dart" else hosts
                generated.append(GeneratedModule(".".join(module), output, support, settings, self.interfaces(folder / module[-1], target), hosts))
        except SemanticError as error:
            raise SnippetError(f"{error.span.source_name}:{error.span.line}:{error.span.column}: {error.code}: {error}") from error

        return generated
