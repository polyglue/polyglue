from collections.abc import Iterable, Mapping
from dataclasses import dataclass, field
from os.path import relpath
from pathlib import Path

from polyglue.config_document import ConfigDocument, ConfigValue


# The modules one configuration reaches and the ones it selects.
@dataclass(frozen=True, slots=True)
class Invocation:
    documents: Mapping[tuple[str, ...], ConfigDocument] = field(default_factory=dict)
    selected: tuple[tuple[str, ...], ...] = ()

    # The settings and places of the named modules. The places are relative to one folder, so the identity does not depend on the machine.
    def identity(self, names: Iterable[tuple[str, ...]], folder: Path) -> dict[str, ConfigValue]:
        documents = {".".join(name): self.documents[name] for name in names}
        return {name: {"path": Path(relpath(document.path, folder)).as_posix(), "settings": document.value} for name, document in documents.items()}
