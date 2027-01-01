from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True, slots=True)
class GeneratedModule:
    """The generated output of one module for one target."""

    name: str
    output: Path
    # The support folder of the project, which every module shares.
    support: Path
    settings: dict
    # The interface that declares each operation. The last one wins, because a page shows an interface just before the code that implements it.
    interfaces: dict[str, str]
    # The files and folders of the app that the generated code needs, such as the host types and the adapters of external types.
    hosts: list[Path]
