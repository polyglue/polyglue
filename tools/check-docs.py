"""Check the repository Markdown: relative links, heading anchors, labeled code fences and documented polyglue commands."""

import argparse
import contextlib
import io
import re
import shlex
import unicodedata
from dataclasses import dataclass
from pathlib import Path

from polyglue.cli import command_parser

IGNORED_PARTS = {".git", ".venv", "build", "dist", "tmp", "node_modules", ".dart_tool", ".gradle", ".cxx"}
SHELL_LABELS = {"bash", "sh", "shell", "console"}
LINK = re.compile(r"(?<!\\)!?\[(?:[^\[\]]|\[[^\[\]]*\])*\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)")
HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
FENCE = re.compile(r"^(\s{0,3})(`{3,}|~{3,})(.*)$")
INLINE_CODE = re.compile(r"(`+)(.+?)\1")
# The README is also the PyPI page, which cannot resolve relative links, so it links to the files of the repository by their full address.
REPOSITORY = "https://github.com/polyglue/polyglue/blob/main/"
EXTERNAL = re.compile(r"^[a-zA-Z][a-zA-Z0-9+.-]*:")


@dataclass(frozen=True, slots=True)
class Finding:
    path: Path
    line: int
    message: str

    def render(self, root: Path) -> str:
        return f"{self.path.relative_to(root).as_posix()}:{self.line}: {self.message}"


@dataclass(frozen=True, slots=True)
class Block:
    label: str
    line: int
    lines: tuple[str, ...]


class MarkdownFile:
    def __init__(self, path: Path) -> None:
        self.path = path
        self.lines = path.read_text(encoding="utf-8").split("\n")
        self.prose: list[tuple[int, str]] = []
        self.blocks: list[Block] = []
        self.unclosed: int | None = None
        self.split()

    def split(self) -> None:
        fence: tuple[str, int, str, list[str]] | None = None

        for number, line in enumerate(self.lines, start=1):
            match = FENCE.match(line)

            if fence is None:
                if match is not None:
                    fence = (match.group(2), number, match.group(3).strip(), [])
                    continue

                self.prose.append((number, line))
                continue

            marker, start, info, body = fence

            if match is not None and match.group(2)[0] == marker[0] and len(match.group(2)) >= len(marker) and not match.group(3).strip():
                self.blocks.append(Block(info.split()[0] if info else "", start, tuple(body)))
                fence = None
                continue

            body.append(line)

        if fence is not None:
            self.unclosed = fence[1]

    def anchors(self) -> set[str]:
        anchors: set[str] = set()
        counts: dict[str, int] = {}

        for _, line in self.prose:
            match = HEADING.match(line)

            if match is None:
                continue

            slug = heading_slug(match.group(2))
            seen = counts.get(slug, 0)
            counts[slug] = seen + 1
            anchors.add(slug if seen == 0 else f"{slug}-{seen}")

        return anchors


def heading_slug(text: str) -> str:
    plain = INLINE_CODE.sub(lambda match: match.group(2), text)
    plain = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", plain)
    plain = re.sub(r"<[^>]+>", "", plain).lower()
    kept = "".join(character for character in plain if character in " -_" or unicodedata.category(character)[0] in {"L", "N"})
    return kept.replace(" ", "-")


class DocsChecker:
    def __init__(self, root: Path) -> None:
        self.root = root
        self.parser = command_parser()
        self.files: dict[Path, MarkdownFile] = {}

    def markdown_paths(self) -> list[Path]:
        return sorted(path for path in self.root.rglob("*.md") if not IGNORED_PARTS.intersection(path.relative_to(self.root).parts))

    def document(self, path: Path) -> MarkdownFile:
        if path not in self.files:
            self.files[path] = MarkdownFile(path)

        return self.files[path]

    def check(self, paths: list[Path]) -> list[Finding]:
        findings: list[Finding] = []

        for path in paths:
            document = self.document(path)
            findings.extend(self.check_fences(document))
            findings.extend(self.check_links(document))
            findings.extend(self.check_commands(document))

        return findings

    def check_fences(self, document: MarkdownFile) -> list[Finding]:
        findings = [Finding(document.path, block.line, "Code fence has no language label") for block in document.blocks if not block.label]

        if document.unclosed is not None:
            findings.append(Finding(document.path, document.unclosed, "Code fence is never closed"))

        return findings

    def check_links(self, document: MarkdownFile) -> list[Finding]:
        findings: list[Finding] = []

        for number, line in document.prose:
            text = INLINE_CODE.sub("", line)

            for match in LINK.finditer(text):
                problem = self.link_problem(document.path, match.group(1))

                if problem is not None:
                    findings.append(Finding(document.path, number, problem))

        return findings

    def link_problem(self, source: Path, target: str) -> str | None:
        published = target.startswith(REPOSITORY)

        if EXTERNAL.match(target) and not published:
            return None

        folder = self.root.resolve() if published else source.parent
        location, _, anchor = target.removeprefix(REPOSITORY).partition("#")
        destination = (folder / location).resolve() if location else source

        if not destination.exists():
            return f"Link target {target} does not exist"

        if not anchor or destination.suffix != ".md":
            return None

        if anchor.lower() not in self.document(destination).anchors():
            return f"Link anchor #{anchor} is not a heading in {destination.relative_to(self.root).as_posix()}"

        return None

    def check_commands(self, document: MarkdownFile) -> list[Finding]:
        findings: list[Finding] = []

        for block in document.blocks:
            if block.label not in SHELL_LABELS:
                continue

            for offset, line in enumerate(block.lines, start=1):
                command = polyglue_command(line)

                if command is None:
                    continue

                problem = self.command_problem(command)

                if problem is not None:
                    findings.append(Finding(document.path, block.line + offset, problem))

        return findings

    def command_problem(self, command: str) -> str | None:
        rejection = f"Documented command is not accepted by the polyglue CLI: {command}"

        try:
            arguments = shlex.split(command, comments=True)[1:]
        except ValueError:
            return rejection

        output = io.StringIO()

        try:
            with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
                self.parser.parse_args(arguments)
        except SystemExit as error:
            return None if error.code == 0 else rejection

        return None


def polyglue_command(line: str) -> str | None:
    command = line.strip().removeprefix("$ ").strip().removeprefix("uv run --locked ")

    if not command.startswith("polyglue ") or command.endswith("\\"):
        return None

    return command


def main() -> int:
    options = argparse.ArgumentParser(description=__doc__)
    options.add_argument("--root", type=Path, default=Path.cwd())
    root = options.parse_args().root.resolve()
    checker = DocsChecker(root)

    findings = checker.check(checker.markdown_paths())

    for finding in findings:
        print(finding.render(root))

    print(f"Checked {len(checker.markdown_paths())} Markdown files: {len(findings)} findings")
    return 1 if findings else 0


if __name__ == "__main__":
    raise SystemExit(main())
