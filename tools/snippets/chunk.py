from dataclasses import dataclass

from snippets.chunk_kind import ChunkKind


@dataclass(frozen=True, slots=True)
class Chunk:
    """A top-level import, declaration or statement of a snippet, with the names it declares and the names it uses."""

    kind: ChunkKind
    text: str
    names: frozenset[str]
    uses: frozenset[str]
