import json
from dataclasses import dataclass
from hashlib import sha256

from polyglue.config_document import ConfigValue
from polyglue.native_dependency import NativeDependency
from polyglue.public_api import PublicApi
from polyglue.source_discovery import discover_sources
from polyglue.source_manifest import SourceManifest

FORMAT = 1


# Everything that can change generated output except the templates, which are known only after lookup. The fingerprint adds the template hashes.
@dataclass(frozen=True, slots=True)
class GenerationInputs:
    generator_version: str
    target: str
    targets: tuple[str, ...]
    settings: ConfigValue
    sources: dict[str, str]
    dependencies: dict[str, dict[str, str]]
    support: str
    formatter: dict[str, object] | None = None

    @classmethod
    def collect(cls, manifest: SourceManifest, target: str, generator_version: str, support: dict[str, bytes], dependencies: tuple[NativeDependency, ...], formatter: dict[str, object] | None = None) -> "GenerationInputs":
        root = manifest.path.parent
        sources = {path.relative_to(root).as_posix(): sha256(path.read_bytes()).hexdigest() for path in discover_sources(manifest.path, manifest.sources, excludes=manifest.excludes)}
        dependency_identities = {".".join(item.plan.module): {"header": item.header, "namespace": item.namespace, "public_api": PublicApi.digest(item.plan), "abi": sha256(item.inventory.document()).hexdigest()} for item in dependencies}
        return cls(generator_version, target, manifest.targets, manifest.document.value, sources, dependency_identities, GenerationInputs.support_identity(support), formatter)

    @staticmethod
    def support_identity(support: dict[str, bytes]) -> str:
        listing = "".join(f"{name}\n{sha256(contents).hexdigest()}\n" for name, contents in sorted(support.items()))
        return sha256(listing.encode("utf-8")).hexdigest()

    def fingerprint(self, templates: dict[str, dict[str, str]]) -> str:
        document = {"format": FORMAT, "generator_version": self.generator_version, "target": self.target, "targets": list(self.targets), "settings": self.settings, "sources": self.sources, "dependencies": self.dependencies, "support": self.support, "templates": templates}

        if self.formatter is not None:
            document["formatter"] = self.formatter

        return sha256(json.dumps(document, sort_keys=True).encode("utf-8")).hexdigest()
