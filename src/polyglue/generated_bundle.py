from dataclasses import dataclass, field
from pathlib import Path


# The code of one module for one target, in the folder that holds one folder per language. A bundle without files is reused as the manifest records it.
@dataclass(frozen=True, slots=True)
class GeneratedBundle:
    module: tuple[str, ...]
    target: str
    folder: Path
    files: dict[str, bytes] | None = None
    metadata: dict[str, object] = field(default_factory=dict)
