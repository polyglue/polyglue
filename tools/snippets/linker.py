from snippets.block import Block
from snippets.chunk import Chunk
from snippets.chunk_kind import ChunkKind
from snippets.scoping import Scoping
from snippets.unit import Unit


class Linker:
    """Completes a snippet with the chunks that declare the names it uses. The sources are in the order a reader looks them up, and the nearest declaration in a source wins."""

    def __init__(self, sources: list[list[Chunk]], scoping: Scoping, imports: list[Chunk], provided: set[str]) -> None:
        self.sources = sources
        self.scoping = scoping
        self.imports = imports
        self.provided = provided

    def link(self, block: Block, chunks: list[Chunk]) -> Unit:
        # The imports of the context have no names of their own in most languages, so every snippet gets them.
        linked = list(self.imports)
        own = self.provided | {name for chunk in chunks for name in chunk.names}
        # The code above a snippet may need a variable that the snippet declares again, unless the language forbids it.
        fixed = {name for chunk in chunks if chunk.kind is not ChunkKind.STATEMENT or self.scoping is Scoping.UNIQUE for name in chunk.names}

        for chunk in chunks:
            self.complete(chunk, own, fixed, linked)

        return Unit(block, tuple(linked), tuple(chunks))

    # Every chunk is added after the chunks it needs, so the finished source file declares each name before its first use.
    def complete(self, chunk: Chunk, known: set[str], fixed: set[str], linked: list[Chunk]) -> None:
        for name in sorted(chunk.uses - known - self.provided):
            present = fixed | {found for other in linked for found in other.names}
            found = None if name in present else self.find(name, chunk.kind is ChunkKind.STATEMENT or self.scoping is Scoping.SCRIPT)

            if found is None or found.names & present:
                continue

            self.complete(found, set(found.names), fixed | found.names, linked)
            linked.append(found)

    def find(self, name: str, local: bool) -> Chunk | None:
        return next((chunk for source in self.sources for chunk in reversed(source) if name in chunk.names and chunk.kind is not ChunkKind.METHOD and (local or chunk.kind is not ChunkKind.STATEMENT)), None)
