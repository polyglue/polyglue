import re
from collections.abc import Iterator
from pathlib import Path

from snippets.block import Block
from snippets.snippet_error import SnippetError

FENCE = re.compile(r"^(`{3,})\s*(\S*)")
HEADING = re.compile(r"^#{1,6}\s+(.*?)\s*$")
TITLE = re.compile(r"\*\*[^*]+? · ([^*]+)\*\*")


class Page:
    """Reads the fenced code blocks of one Markdown page in order."""

    def __init__(self, name: str, text: str) -> None:
        self.name = name
        self.blocks: list[Block] = []
        self.headings: list[str] = []
        self.read(text)

    @classmethod
    def load(cls, docs: Path, path: Path) -> "Page":
        return cls(path.relative_to(docs).with_suffix("").as_posix(), path.read_text(encoding="utf-8"))

    def read(self, text: str) -> None:
        above = ""
        lines = iter(enumerate(text.split("\n"), start=1))

        for number, line in lines:
            fence = FENCE.match(line)
            heading = HEADING.match(line)

            if fence is not None:
                self.blocks.append(self.block(fence, number, above, lines))
            elif heading is not None:
                self.headings.append(heading.group(1))

            if line.strip():
                above = line

    def block(self, fence: re.Match[str], number: int, above: str, lines: Iterator[tuple[int, str]]) -> Block:
        body: list[str] = []
        title = TITLE.search(above)

        if title is None:
            raise SnippetError(f"docs/{self.name}.md:{number}: The code block has no label line such as **Swift · Create a Cart** above it")

        for _, line in lines:
            if line.startswith(fence.group(1)):
                break

            body.append(line)

        heading = self.headings[-1] if self.headings else ""
        return Block(self.name, fence.group(2), title.group(1), heading, number, "\n".join(body) + "\n")
