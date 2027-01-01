from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True, slots=True)
class SourceModule:
    manifest: Path
    dependencies: frozenset[tuple[str, ...]] = frozenset()
    sources: tuple[str, ...] = ("idl/**/*.idl",)
    excludes: tuple[str, ...] = ()
