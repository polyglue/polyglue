from dataclasses import dataclass

from polyglue.external_adapter import ExternalAdapter


# How one target sees an external type: a host type with its adapter, or the canonical representation itself when the descriptor exposes it.
@dataclass(frozen=True, slots=True)
class ExternalTarget:
    type: str | None
    references: tuple[str, ...]
    adapter: ExternalAdapter | None
