import json
from dataclasses import dataclass
from functools import cache
from hashlib import sha256
from importlib.resources import files

from polyglue.config_document import ConfigValue
from polyglue.native_dependency import NativeDependency
from polyglue.public_api import PublicApi
from polyglue.source_discovery import discover_sources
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
    settings: ConfigValue
    modules: dict[str, ConfigValue]
    selected: list[str]
    sources: list[str]
    dependencies: dict[str, dict[str, str]]
    support: str
    formatter: dict[str, object] | None = None
    external_types: dict[str, str] | None = None

    @classmethod
    def collect(cls, manifest: SourceManifest, target: str, generator_version: str, support: dict[str, bytes], dependencies: tuple[NativeDependency, ...], formatter: dict[str, object] | None = None) -> "GenerationInputs":
        # The contents in their stable order, because a source may live outside the module folder, where its path depends on the machine.
        sources = [sha256(path.read_bytes()).hexdigest() for path in discover_sources(manifest.path, manifest.sources, excludes=manifest.excludes)]
        dependency_identities = {".".join(item.plan.module): {"header": item.header, "namespace": item.namespace, "public_api": PublicApi.digest(item.plan), "abi": sha256(item.inventory.document()).hexdigest()} for item in dependencies}
        # A bundle names the packages and folders of the modules it uses, so their settings and places change its output.
        whole = target in PROJECT_TARGETS
        modules = manifest.invocation.identity(manifest.invocation.documents if whole else (item.plan.module for item in dependencies), manifest.path.parent)
        selected = sorted(".".join(name) for name in manifest.invocation.selected) if whole else []
        external_types = {external.descriptor: external.digest for external in manifest.external_types}
        return cls(generator_version, target, manifest.targets, manifest.document.value, modules, selected, sources, dependency_identities, GenerationInputs.support_identity(support), formatter, external_types or None)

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
            "settings": self.settings,
            "modules": self.modules,
            "selected": self.selected,
            "sources": self.sources,
            "dependencies": self.dependencies,
            "support": self.support,
            "templates": templates,
        }

        if self.formatter is not None:
            document["formatter"] = self.formatter

        # A descriptor changes the external types the module adds, so its content is an input even when the module YAML still names the same file.
        if self.external_types is not None:
            document["external_types"] = self.external_types

        return sha256(json.dumps(document, sort_keys=True).encode("utf-8")).hexdigest()
