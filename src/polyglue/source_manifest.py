from dataclasses import dataclass, field
from pathlib import Path

from polyglue.config_document import ConfigDocument
from polyglue.file_header import FileHeader
from polyglue.naming_policy import NamingPolicy
from polyglue.template_settings import TemplateSettings


@dataclass(frozen=True, slots=True)
class SourceManifest:
    path: Path
    name: tuple[str, ...]
    version: str | None
    sources: tuple[str, ...]
    excludes: tuple[str, ...]
    dependencies: tuple[tuple[Path, str | None], ...]
    targets: tuple[str, ...]
    outputs: tuple[tuple[str, str], ...]
    c_prefix: str | None
    cpp_namespace: str | None
    objc_module: str | None
    objc_prefix: str | None
    kotlin_package: str | None
    dart_package: str | None
    limits: dict[str, int]
    naming: dict[str, NamingPolicy]
    include_prefixes: dict[str, str]
    templates: dict[str, TemplateSettings]
    aliases: tuple[str, ...]
    document: ConfigDocument
    kotlin_min_sdk: int
    swift_module: str | None
    wasm_module: str | None = None
    file_headers: dict[str, FileHeader] = field(default_factory=dict)
    python_package: str | None = None
    java_package: str | None = None
    csharp_namespace: str | None = None
    csharp_library: str | None = None

    def output(self, target: str) -> str:
        return dict(self.outputs).get(target, f"generated/{target}")
