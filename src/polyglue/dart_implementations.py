from dataclasses import dataclass
from pathlib import Path


# The Dart library that defines the implementation classes the IDL names, and the package that holds it.
@dataclass(frozen=True, slots=True)
class DartImplementations:
    package: str
    library: str
    root: Path
