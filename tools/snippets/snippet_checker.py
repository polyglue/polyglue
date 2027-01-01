import shutil
from pathlib import Path

from snippets.block import Block
from snippets.chunk import Chunk
from snippets.chunk_kind import ChunkKind
from snippets.code_context import CodeContext
from snippets.environment import Environment
from snippets.languages.idl import Idl
from snippets.languages.language import Language
from snippets.linker import Linker
from snippets.page import Page
from snippets.page_context import PageContext
from snippets.page_planner import PagePlanner
from snippets.project import Project
from snippets.snippet_error import SnippetError
from snippets.splitter import Splitter
from snippets.unit import Unit

ALIASES = {"objective-c": "objc", "javascript": "js", "typescript": "ts"}
# Blocks that hold no code of a target language: check-docs.py checks the shell commands, and the workflows build the example projects behind the build files.
OTHER = {"bash", "sh", "text", "yaml", "cmake", "xml", "html", "jinja", "proguard"}


class SnippetChecker:
    """Checks that every code block of the guides compiles against the bindings of its page or is listed with a reason."""

    def __init__(self, root: Path, languages: list[Language | Idl]) -> None:
        self.root = root
        self.languages = {language.name: language for language in languages}
        docs = root / "docs"
        self.pages = [Page.load(docs, path) for path in sorted(docs.rglob("*.md"))]
        self.folder = root / "conformance/snippets"
        self.contexts = {page.name: PageContext.load(self.folder / f"{page.name}.yaml") for page in self.pages}

    def listed(self) -> list[str]:
        """Finds the blocks that no check covers and the contexts that name no block or no page."""
        files = {path.relative_to(self.folder).with_suffix("").as_posix() for path in self.folder.rglob("*.yaml")}
        problems = [f"conformance/snippets/{name}.yaml: The context belongs to no page of the guides" for name in sorted(files - self.contexts.keys())]

        for page in self.pages:
            known = {(self.language(block), block.title) for block in page.blocks}
            problems += [f"{block.name()} has a language that the snippet check does not know" for block in page.blocks if self.language(block) not in self.languages and self.language(block) not in OTHER]
            context = self.contexts[page.name]
            named = [(name, title) for titles in (context.excluded, context.standalone) for name, listed in titles.items() for title in listed]
            named += [("idl", title) for title in [*context.asides, *(title for scope in (context.page, *context.sections.values()) for module in scope.modules.values() for title in module.get("blocks", []))]]
            problems += [f"docs/{page.name}.md: The context names the {name} snippet '{title}', which does not exist" for name, title in named if (name, title) not in known]

        return problems

    # The name of the check that a block belongs to.
    def language(self, block: Block) -> str:
        name = ALIASES.get(block.language, block.language)
        return self.contexts[block.page].dialects.get(name, name)

    def blocks(self, name: str, only: str | None = None, excluded: bool = False) -> list[Block]:
        return [block for page in self.pages if only in (None, page.name) for block in page.blocks if self.language(block) == name and (block.title in self.contexts[page.name].excluded.get(name, {})) is excluded]

    def check(self, name: str, work: Path, only: str | None = None) -> dict[str, str]:
        """Compiles the snippets of one language and returns the messages of each block that fails."""
        checker = self.languages[name]
        folder = work / name
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        blocks = set(self.blocks(name, only))
        members: dict[Environment, list[Unit]] = {}

        for page in self.pages:
            wanted = [block for block in page.blocks if block in blocks]

            if wanted:
                environments = PagePlanner(self.root, page, self.contexts[page.name]).plan()

                for block in wanted:
                    members.setdefault(environments[block.line], []).append(Unit(block, (), ()) if isinstance(checker, Idl) else self.link(checker, page, block))

        projects = [self.project(checker, folder / f"environment-{number}", environment, units) for number, (environment, units) in enumerate(members.items(), start=1)]
        failures = checker.check(projects, folder) if projects else {}
        units = {unit.key(): unit for project in projects for unit in project.units}
        return {units[key].block.name(): output for key, output in sorted(failures.items(), key=lambda entry: (units[entry[0]].block.page, units[entry[0]].block.line))}

    def project(self, checker: Language | Idl, folder: Path, environment: Environment, units: list[Unit]) -> Project:
        if isinstance(checker, Idl):
            environment.write(self.root, folder, "cpp")
            return Project(folder, [], units)

        try:
            return Project(folder, environment.generate(self.root, folder, checker.target), units)
        except SnippetError as error:
            raise SnippetError(f"{units[0].block.name()}: The bindings of its page cannot be generated: {error}") from error

    def link(self, checker: Language, page: Page, block: Block) -> Unit:
        splitter = Splitter(checker.syntax)
        context = self.contexts[page.name]

        if block.title in context.standalone.get(checker.name, []):
            return Unit(block, (), tuple(splitter.split(block.text)), standalone=True)

        shared = self.chunks(checker, splitter, context.page.code.get(checker.name))
        section = self.chunks(checker, splitter, context.sections[block.heading].code.get(checker.name)) if block.heading in context.sections else []
        others = self.blocks(checker.name, page.name)
        above = [chunk for other in others if other.line < block.line for chunk in splitter.split(other.text)]
        # The linker reads each source from its end, where the nearest declaration of the code above stands, so the code below is in reverse order.
        below = [chunk for other in reversed(others) if other.line > block.line for chunk in splitter.split(other.text) if chunk.kind is ChunkKind.DECLARATION]
        return Linker([section, above, shared, below], checker.scoping, [chunk for chunk in shared + section if chunk.kind is ChunkKind.IMPORT], set(context.provided)).link(block, splitter.split(block.text))

    @staticmethod
    def chunks(checker: Language, splitter: Splitter, code: CodeContext | None) -> list[Chunk]:
        if code is None:
            return []

        variables = [Chunk(ChunkKind.DECLARATION, checker.variable(name, kind), frozenset({name}), frozenset(splitter.words(kind))) for name, kind in code.variables.items()]
        return variables + splitter.split(code.source)
