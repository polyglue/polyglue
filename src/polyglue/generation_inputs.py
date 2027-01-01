import json
from dataclasses import dataclass, field
from functools import cache
from hashlib import sha256
from importlib.resources import files
from os.path import relpath
from pathlib import Path

from polyglue.config_document import ConfigValue
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_manifest import SourceManifest

FORMAT = 1


# Everything that can change generated output except the templates, which are known only after lookup. The fingerprint adds the template hashes.
@dataclass(frozen=True, slots=True)
class GenerationInputs:
    generator_version: str
    target: str
    targets: tuple[str, ...]
    module: str
    modules: dict[str, dict[str, ConfigValue]]
    # The support folder, relative to the folder of the output, because generated code names it by that path.
    support: str
    # The folder that gathers the bundles of the project, which decides the relative paths between them.
    output: str | None
    formatters: dict[str, dict[str, object]] = field(default_factory=dict)

    @classmethod
    def collect(cls, manifest: SourceManifest, analysis: SourceAnalysis, target: str, generator_version: str, support: str, formatters: dict[str, dict[str, object]]) -> "GenerationInputs":
        # A bundle holds names, defaults, layouts and folders of the modules it uses, so everything they are read from changes its output.
        names = manifest.invocation.closure(manifest.name)
        modules = manifest.invocation.identity(names, manifest.path.parent)

        # The hashes come from the text that was parsed, so a file that changes during generation never passes for the one the output was made from. They keep the source order without its paths, because a source outside the module folder has a path that depends on the machine.
        for name in names:
            modules[".".join(name)]["sources"] = [unit.digest for unit in analysis.units if unit.header.name == name]
            modules[".".join(name)]["external_types"] = {external.descriptor: external.digest for identity, external in analysis.external_types.items() if identity[:-1] == name}

        gathered = manifest.invocation.output
        output = Path(relpath(manifest.invocation.root / gathered, manifest.path.parent)).as_posix() if gathered is not None else None
        return cls(generator_version, target, manifest.targets, ".".join(manifest.name), modules, support, output, formatters)

    @staticmethod
    def support_identity(support: dict[str, bytes]) -> str:
        listing = "".join(f"{name}\n{sha256(contents).hexdigest()}\n" for name, contents in sorted(support.items()))
        return sha256(listing.encode("utf-8")).hexdigest()

    # The code and grammar of the generator itself, because two builds of one version can generate different output.
    @staticmethod
    @cache
    def generator_identity() -> str:
        return GenerationInputs.support_identity({item.name: item.read_bytes() for item in files("polyglue").iterdir() if item.name.endswith((".py", ".lark"))})

    def fingerprint(self, templates: dict[str, dict[str, dict[str, str]]]) -> str:
        document = {
            "format": FORMAT,
            "generator_version": self.generator_version,
            "generator": self.generator_identity(),
            "target": self.target,
            "targets": list(self.targets),
            "module": self.module,
            "modules": self.modules,
            "support": self.support,
            "output": self.output,
            "formatters": self.formatters,
            "templates": templates,
        }

        return sha256(json.dumps(document, sort_keys=True).encode("utf-8")).hexdigest()
