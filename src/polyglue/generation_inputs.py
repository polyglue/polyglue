import json
from dataclasses import dataclass
from functools import cache
from hashlib import sha256
from importlib.resources import files

from polyglue.config_document import ConfigValue
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_manifest import SourceManifest

FORMAT = 1
# Targets whose modules share one support package per project, so every module of the project decides where it is.
PROJECT_TARGETS = frozenset({"dart", "flutter"})


# Everything that can change generated output except the templates, which are known only after lookup. The fingerprint adds the template hashes.
@dataclass(frozen=True, slots=True)
class GenerationInputs:
    generator_version: str
    target: str
    targets: tuple[str, ...]
    module: str
    modules: dict[str, dict[str, ConfigValue]]
    selected: list[str]
    support: str
    formatter: dict[str, object] | None = None

    @classmethod
    def collect(cls, manifest: SourceManifest, analysis: SourceAnalysis, target: str, generator_version: str, support: dict[str, bytes], formatter: dict[str, object] | None = None) -> "GenerationInputs":
        # A bundle holds names, defaults, layouts and folders of the modules it uses, so everything they are read from changes its output.
        whole = target in PROJECT_TARGETS
        names = frozenset(manifest.invocation.documents) if whole else manifest.invocation.closure(manifest.name)
        modules = manifest.invocation.identity(names, manifest.path.parent)

        # The hashes come from the text that was parsed, so a file that changes during generation never passes for the one the output was made from. They keep the source order without its paths, because a source outside the module folder has a path that depends on the machine.
        for name in names:
            modules[".".join(name)]["sources"] = [unit.digest for unit in analysis.units if unit.header.name == name]
            modules[".".join(name)]["external_types"] = {external.descriptor: external.digest for identity, external in analysis.external_types.items() if identity[:-1] == name}

        selected = sorted(".".join(name) for name in manifest.invocation.selected) if whole else []
        return cls(generator_version, target, manifest.targets, ".".join(manifest.name), modules, selected, GenerationInputs.support_identity(support), formatter)

    @staticmethod
    def support_identity(support: dict[str, bytes]) -> str:
        listing = "".join(f"{name}\n{sha256(contents).hexdigest()}\n" for name, contents in sorted(support.items()))
        return sha256(listing.encode("utf-8")).hexdigest()

    # The code and grammar of the generator itself, because two builds of one version can generate different output.
    @staticmethod
    @cache
    def generator_identity() -> str:
        return GenerationInputs.support_identity({item.name: item.read_bytes() for item in files("polyglue").iterdir() if item.name.endswith((".py", ".lark"))})

    def fingerprint(self, templates: dict[str, dict[str, str]]) -> str:
        document = {
            "format": FORMAT,
            "generator_version": self.generator_version,
            "generator": self.generator_identity(),
            "target": self.target,
            "targets": list(self.targets),
            "module": self.module,
            "modules": self.modules,
            "selected": self.selected,
            "support": self.support,
            "templates": templates,
        }

        if self.formatter is not None:
            document["formatter"] = self.formatter

        return sha256(json.dumps(document, sort_keys=True).encode("utf-8")).hexdigest()
