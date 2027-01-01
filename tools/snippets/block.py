from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class Block:
    """One fenced code block of a page, with the label line above it and the heading it belongs to."""

    page: str
    language: str
    title: str
    heading: str
    line: int
    text: str

    def place(self) -> str:
        return f"docs/{self.page}.md:{self.line}"

    def name(self) -> str:
        return f"{self.place()}: {self.language} snippet '{self.title}'"
