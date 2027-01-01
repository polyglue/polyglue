from pathlib import Path

from polyglue.config_document import ConfigDocument, ConfigValue
from polyglue.config_schema import setting_for
from polyglue.source_manifest import SourceManifest


# The settings one configuration file sets, each with its location, and the defaults that depend on the module: its name, sources, excludes and output folders.
class ConfigReport:
    def __init__(self, document: ConfigDocument, root: Path) -> None:
        self.document = document
        self.root = root

    def entries(self) -> list[dict[str, ConfigValue]]:
        explicit = sorted(self.leaves(self.document.value, ""))
        return [self.row(key, value, self.origin(key)) for key, value in explicit]

    def module_entries(self, manifest: SourceManifest) -> list[dict[str, ConfigValue]]:
        explicit = dict(self.leaves(self.document.value, ""))
        defaults = {"module.name": ".".join(manifest.name), "sources": list(manifest.sources), "excludes": list(manifest.excludes)}

        for target in manifest.targets:
            defaults[f"targets.{target}.output"] = manifest.output(target)

        rows = [self.row(key, value, self.origin(key)) for key, value in explicit.items()]
        rows.extend(self.row(key, value, "default") for key, value in defaults.items() if key not in explicit)
        return sorted(rows, key=lambda row: str(row["key"]))

    def leaves(self, value: ConfigValue, prefix: str) -> list[tuple[str, ConfigValue]]:
        if not isinstance(value, dict):
            return [(prefix, value)]

        setting = setting_for(prefix) if prefix else None

        if setting is not None and setting.type != "mapping":
            return [(prefix, value)]

        return [leaf for name, child in value.items() for leaf in self.leaves(child, f"{prefix}.{name}" if prefix else name)]

    def origin(self, key: str) -> str:
        span = self.document.span(key)
        source = Path(span.source_name)
        name = source.relative_to(self.root).as_posix() if source.is_relative_to(self.root) else source.as_posix()
        return f"{name}:{span.line}:{span.column}"

    @staticmethod
    def row(key: str, value: ConfigValue, origin: str) -> dict[str, ConfigValue]:
        return {"key": key, "value": value, "origin": origin}
