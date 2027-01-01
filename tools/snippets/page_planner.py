import re
from pathlib import Path

from snippets.block import Block
from snippets.chunk import Chunk
from snippets.chunk_kind import ChunkKind
from snippets.environment import Environment
from snippets.page import Page
from snippets.page_context import PageContext
from snippets.scope import Scope
from snippets.snippet_error import SnippetError
from snippets.splitter import Splitter
from snippets.syntax import Syntax

NAME = re.compile(r"(?:(?:public|private|async)\s+)*(?:record|enum|flags|variant|interface|callback|const)\s+(\w+)")
SPECIALIZED = re.compile(r"specialize\b.*\bas\s+(\w+)")
IDL = Syntax(imports=re.compile(r"import\b"), declarations=re.compile(r"\w"), bindings=(NAME, SPECIALIZED), prefix=re.compile(r"@|//"), continuation=re.compile(r"[})]"))
IMPORTED = re.compile(r"import (\w+(?:\.\w+)*)\.(\{[^}]*\}|\w+);")
COMMENT = re.compile(r"(?m)^\s*//.*\n")
# The first name before a parenthesis that is no annotation.
OPERATION = re.compile(r"(?m)(?:^|[;{])\s*(?:@.*\n\s*)*(?:static )?(?:async )?(\w+)\(")


class PagePlanner:
    """Gives every block of a page its environment. A block sees each IDL declaration of the page until a later block describes the same name in another way."""

    def __init__(self, root: Path, page: Page, context: PageContext) -> None:
        self.root = root
        self.page = page
        self.context = context
        self.splitter = Splitter(IDL)
        self.environments: dict[int, Environment] = {}
        # The complete module of the page, which a section with its own module may import.
        self.complete: dict[str, dict] = {}
        unknown = sorted(set(context.sections) - set(page.headings))

        if unknown:
            raise SnippetError(f"docs/{page.name}.md: The context names headings that do not exist: {', '.join(unknown)}")

    def plan(self) -> dict[int, Environment]:
        # A section that names its own module starts from an empty one, and every other section shares the module of the page.
        own = {heading: section for heading, section in self.context.sections.items() if section.module is not None}
        self.complete = self.walk([block for block in self.page.blocks if block.heading not in own], self.context.page)

        for heading, section in own.items():
            self.walk([block for block in self.page.blocks if block.heading == heading], section)

        return self.environments

    def walk(self, blocks: list[Block], scope: Scope) -> dict[str, dict]:
        waiting: list[Block] = []
        elsewhere = {*self.context.excluded.get("idl", {}), *(title for described in (self.context.page, *self.context.sections.values()) for entry in described.modules.values() for title in entry.get("blocks", []))}
        declared = self.supplied(scope)

        for block in blocks:
            described = block.language == "idl" and block.title not in elsewhere
            found = self.declarations(block.text) if described else {}

            if block.title in self.context.asides:
                self.settle([block], scope, joined(declared, found))
                continue

            if any(name in declared and declared[name].text != chunk.text for name, chunk in found.items()):
                self.settle(waiting, scope, declared)
                waiting = []

            declared = joined(declared, found)
            waiting.append(block)

        self.settle(waiting, scope, declared)
        return self.module(scope, declared)

    def supplied(self, scope: Scope) -> dict[str, Chunk]:
        texts = [(self.root / path).read_text(encoding="utf-8") for path in scope.idl_files]
        return self.declarations("\n".join([*texts, scope.idl]))

    # A section often shows a part of an interface of an example. Its context then adds the operations the section leaves out, and never replaces what a block of the section shows.
    def completed(self, heading: str, declared: dict[str, Chunk], supplied: dict[str, Chunk]) -> dict[str, Chunk]:
        blocks = [block for block in self.page.blocks if block.heading == heading and block.language == "idl" and block.title not in [*self.context.asides, *self.context.excluded.get("idl", {})]]
        texts = {chunk.text for block in blocks for chunk in self.declarations(block.text).values()}
        shown = {name for name, chunk in declared.items() if chunk.text in texts}
        hidden = {name: chunk for name, chunk in supplied.items() if name not in shown}
        # What the section shows stays last, so a method without its class implements the interface the reader just saw.
        extended = {name: self.extended(chunk, supplied[name]) if name in supplied else chunk for name, chunk in declared.items() if name in shown}
        return joined(joined(declared, hidden), extended)

    def extended(self, chunk: Chunk, other: Chunk) -> Chunk:
        body = re.search(r"\binterface\b[^{]*\{([^}]*)\}", other.text)

        if body is None:
            return chunk

        named = set(OPERATION.findall(chunk.text))
        operations = [text for text in re.split(r"(?<=;)", COMMENT.sub("", body.group(1))) if set(OPERATION.findall(text)) - named]
        text = chunk.text.rstrip().removesuffix("}").rstrip() + "".join(operations) + "\n}\n"
        return self.declarations(text)[next(iter(chunk.names))]

    def declarations(self, text: str) -> dict[str, Chunk]:
        chunks = self.splitter.split(text)
        unnamed = [chunk for chunk in chunks if not chunk.names]

        if unnamed:
            raise SnippetError(f"docs/{self.page.name}.md: The IDL holds text that is no declaration: {unnamed[0].text.strip()}")

        return {chunk.text if chunk.kind is ChunkKind.IMPORT else next(iter(chunk.names)): chunk for chunk in chunks}

    def settle(self, blocks: list[Block], scope: Scope, declared: dict[str, Chunk]) -> None:
        for block in blocks:
            section = self.context.sections.get(block.heading, scope)
            # Only the section itself sees the IDL of its context.
            visible = self.completed(block.heading, declared, self.supplied(section)) if block.heading in self.context.sections else declared
            # A section with its own module takes a module of the page only when its IDL imports it.
            shared = {name: entry for name, entry in self.context.page.modules.items() if any(re.match(rf"import {name}\b", chunk.text.lstrip()) for chunk in visible.values())}
            modules = self.module(scope, visible) | shared | scope.modules | section.modules
            self.environments[block.line] = Environment.of({name: self.resolved(name, entry) for name, entry in modules.items()})

    def module(self, scope: Scope, declared: dict[str, Chunk]) -> dict[str, dict]:
        if not declared:
            return {}

        if scope.module is None:
            raise SnippetError(f"docs/{self.page.name}.md: Name the module of the IDL blocks in the context file")

        imports = "\n".join(chunk.text for chunk in declared.values() if chunk.kind is ChunkKind.IMPORT)
        text = merged(imports) + "\n".join(chunk.text for chunk in declared.values() if chunk.kind is not ChunkKind.IMPORT)
        return {scope.module: {"idl": text, "targets": scope.targets, "external_types": scope.external_types, "hosts": scope.hosts}}

    # An entry with page set to true stands for the module of the page itself, with settings of its own. An entry with blocks takes the IDL blocks of those titles.
    def resolved(self, name: str, entry: dict) -> dict:
        if "blocks" in entry:
            texts = {block.title: block.text for block in self.page.blocks if block.language == "idl"}
            return entry | {"idl": "\n".join([entry.get("idl", ""), *(texts[title] for title in entry["blocks"])])}

        return entry | {"idl": self.complete[name]["idl"], "targets": self.complete[name]["targets"] | entry.get("targets", {})} if entry.get("page") else entry


# Two blocks may import the same name, which one module does once.
def merged(imports: str) -> str:
    names: dict[str, None] = dict.fromkeys(f"{module}.{name}" for module, listed in IMPORTED.findall(imports) for name in re.findall(r"\w+", listed))
    return "".join(f"import {name};\n" for name in names)


# A name that is described again moves to the end, because its last description is the newest one.
def joined(declared: dict[str, Chunk], found: dict[str, Chunk]) -> dict[str, Chunk]:
    return {name: chunk for name, chunk in declared.items() if name not in found} | found
