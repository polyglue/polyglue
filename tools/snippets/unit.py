import re
from dataclasses import dataclass

from snippets.block import Block
from snippets.chunk import Chunk
from snippets.chunk_kind import ChunkKind


@dataclass(frozen=True, slots=True)
class Unit:
    """One snippet together with every chunk it needs from its page and its context, ready to become a source file."""

    block: Block
    linked: tuple[Chunk, ...]
    own: tuple[Chunk, ...]
    # A standalone snippet is a file of the app that the generated code needs, so it compiles without that code.
    standalone: bool = False

    # The key names the source file of the snippet, so a compiler message leads back to the page and the line.
    def key(self) -> str:
        return f"{re.sub(r'[^a-z]+', '_', self.block.page)}_line_{self.block.line}"

    def chunks(self) -> tuple[Chunk, ...]:
        return self.linked + self.own

    def text(self, kind: ChunkKind) -> str:
        return joined(self.chunks(), kind)

    def methods(self) -> list[Chunk]:
        return [chunk for chunk in self.own if chunk.kind is ChunkKind.METHOD]

    # The statements run in one scope. A snippet that declares a name again, which it also needs from the code above it, runs in a scope of its own.
    def statements(self, scope: str) -> str:
        linked = joined(self.linked, ChunkKind.STATEMENT)
        own = joined(self.own, ChunkKind.STATEMENT)
        names = [{name for chunk in chunks if chunk.kind is ChunkKind.STATEMENT for name in chunk.names} for chunks in (self.linked, self.own)]
        return f"{linked}\n{scope}\n{own}}}\n" if names[0] & names[1] else f"{linked}\n{own}"


def joined(chunks: tuple[Chunk, ...], kind: ChunkKind) -> str:
    return "\n".join(chunk.text for chunk in chunks if chunk.kind is kind)
