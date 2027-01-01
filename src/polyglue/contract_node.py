from dataclasses import dataclass

from polyglue.canonical_encoding import CanonicalValue


@dataclass(frozen=True, slots=True)
class ContractNode:
    identity: tuple[str, ...]
    kind: str
    semantic: CanonicalValue
    abi: CanonicalValue
    public: CanonicalValue
    references: frozenset[tuple[str, ...]]
