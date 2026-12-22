from dataclasses import dataclass

from polyglue.config_document import ConfigDocument
from polyglue.external_target import ExternalTarget


# A type a module adds from a versioned descriptor: an existing host class on each target, carried across languages as a canonical PolyGlue representation.
@dataclass(frozen=True, slots=True)
class ExternalType:
    name: str
    version: str
    representation: str
    semantics: str
    ownership: str
    targets: dict[str, ExternalTarget]
    descriptor: str
    digest: str
    document: ConfigDocument

    def manifest_entry(self) -> dict[str, str]:
        return {"version": self.version, "representation": self.representation, "semantics": self.semantics, "ownership": self.ownership, "descriptor": self.descriptor, "sha256": self.digest}
