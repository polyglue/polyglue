from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True, slots=True)
class SourceManifest:
    name: tuple[str, ...]
    version: str | None
    sources: tuple[str, ...]
    excludes: tuple[str, ...]
    dependencies: tuple[tuple[Path, str | None], ...]
    kotlin_package: str | None
    cpp_namespace: str | None
    objc_module: str | None
    objc_prefix: str | None
