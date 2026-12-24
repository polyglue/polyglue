from pathlib import Path

from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config
from snippets.project import Project


class Idl:
    """The IDL blocks themselves, which the generator analyzes as part of the module of their page."""

    name = "idl"

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        failures = {}

        for project in projects:
            try:
                analyze_source_config(project.folder / "polyglue.yaml")
            except SemanticError as error:
                message = f"{error.span.source_name}:{error.span.line}:{error.span.column}: {error.code}: {error}"
                failures |= {unit.key(): message for unit in project.units}

        return failures
