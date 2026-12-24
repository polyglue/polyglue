from dataclasses import dataclass
from pathlib import Path

from snippets.generated_module import GeneratedModule
from snippets.unit import Unit


@dataclass(frozen=True, slots=True)
class Project:
    """One generated environment with the snippets that compile against it."""

    folder: Path
    modules: list[GeneratedModule]
    units: list[Unit]

    # The modules that a snippet imports.
    def imported(self, unit: Unit) -> list[GeneratedModule]:
        return [] if unit.standalone else self.modules
