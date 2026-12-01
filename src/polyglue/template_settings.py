from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True, slots=True)
class TemplateSettings:
    root: Path
    directory: Path | None
    overrides: dict[str, Path]
    inherit_builtin: bool
