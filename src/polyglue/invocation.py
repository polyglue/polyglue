from collections.abc import Iterable, Mapping
from dataclasses import dataclass, field
from os.path import relpath
from pathlib import Path

from polyglue.config_document import ConfigDocument, ConfigValue
from polyglue.dart_implementations import DartImplementations
from polyglue.dependency_graph import dependency_closure


# The modules one configuration reaches and the ones it selects.
@dataclass(frozen=True, slots=True)
class Invocation:
    documents: Mapping[tuple[str, ...], ConfigDocument] = field(default_factory=dict)
    selected: tuple[tuple[str, ...], ...] = ()
    dependencies: Mapping[tuple[str, ...], frozenset[tuple[str, ...]]] = field(default_factory=dict)
    implementations: Mapping[tuple[str, ...], DartImplementations | None] = field(default_factory=dict)
    # The folder of the project YAML and the folder below it that holds the code of every module.
    root: Path = Path()
    output: str | None = None
    # The folder below the project folder that holds the one copy of the support, when the project YAML names it.
    support: str | None = None

    # The folder of the support, below the folder of the YAML that is generated.
    @property
    def support_output(self) -> str:
        return self.support or f"{self.output or 'generated'}/support"

    # A module and every module it reaches.
    def closure(self, name: tuple[str, ...]) -> frozenset[tuple[str, ...]]:
        return dependency_closure(self.dependencies, name, self.documents[name].span()) | {name}

    # The settings, places and Dart libraries of the named modules. The places are relative to one folder, so the identity does not depend on the machine.
    def identity(self, names: Iterable[tuple[str, ...]], folder: Path) -> dict[str, dict[str, ConfigValue]]:
        return {".".join(name): self.module_identity(name, folder) for name in names}

    def module_identity(self, name: tuple[str, ...], folder: Path) -> dict[str, ConfigValue]:
        document = self.documents[name]
        implementations = self.implementations[name]
        library: ConfigValue = None

        if implementations is not None:
            library = {"package": implementations.package, "library": implementations.library, "root": Path(relpath(implementations.root, folder)).as_posix()}

        return {"path": Path(relpath(document.path, folder)).as_posix(), "settings": document.value, "dart_implementations": library}
