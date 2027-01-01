import re
from collections.abc import Callable
from hashlib import sha256
from pathlib import Path

from jinja2 import BaseLoader, Environment, PackageLoader, TemplateNotFound, meta
from jinja2.loaders import split_template_path

from polyglue.real_path import real_path
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.template_catalog import BUILTIN_NAMESPACE, RENDER_MODEL_VERSIONS, template_family
from polyglue.template_settings import TemplateSettings

RENDER_MODEL = re.compile(r"\{#\s*polyglue render-model (\d+)\s*#\}")


# Lookup follows an explicit override, then the template directory, then the built-in catalog when inheritance is on. The builtin/ namespace names a built-in template directly, so an override can wrap the template it replaces. Every loaded template, including partials, is recorded with its source and content hash.
class TemplateLoader(BaseLoader):
    def __init__(self, settings: TemplateSettings | None, span: SourceSpan) -> None:
        self.settings = settings
        self.span = span
        self.builtin = PackageLoader("polyglue", "templates")
        self.selected: dict[str, dict[str, str]] = {}
        self.references: dict[str, tuple[str, ...]] = {}

    def get_source(self, environment: Environment, template: str) -> tuple[str, str, Callable[[], bool]]:
        source = self.find_source(environment, template)
        self.record_references(environment, template, source[0])
        return source

    # A template that reaches itself through includes, imports or extends fails with the chain, so the error names every template in the cycle.
    def record_references(self, environment: Environment, template: str, text: str) -> None:
        referenced = meta.find_referenced_templates(environment.parse(text, name=template))
        self.references[template] = tuple(sorted({name for name in referenced if name is not None}))
        chain = self.path(template, template, [template])

        if chain is not None:
            raise SemanticError("TEMPLATE_RECURSION", f"Template inclusion is recursive: {' -> '.join(chain)}", self.span)

    # Every load is checked, so the recorded graph has no cycle that avoids the newest template, and a search from it always ends.
    def path(self, start: str, goal: str, chain: list[str]) -> list[str] | None:
        for name in self.references.get(start, ()):
            found = [*chain, name] if name == goal else self.path(name, goal, [*chain, name])

            if found is not None:
                return found

        return None

    def find_source(self, environment: Environment, template: str) -> tuple[str, str, Callable[[], bool]]:
        if template.startswith(BUILTIN_NAMESPACE):
            return self.builtin_source(environment, template.removeprefix(BUILTIN_NAMESPACE), template)

        if self.settings is None:
            return self.builtin_source(environment, template, template)

        override = self.settings.overrides.get(template)

        if override is not None:
            return self.custom_source(template, override)

        if self.settings.directory is not None:
            candidate = self.settings.directory.joinpath(*split_template_path(template))

            if candidate.exists() or candidate.is_symlink():
                resolved = real_path(candidate)

                if not resolved.is_relative_to(self.settings.directory) or not resolved.is_file():
                    raise SemanticError("TEMPLATE_PATH", f"Template {template} in the template directory must be a regular file inside that directory", self.span)

                return self.custom_source(template, resolved)

        return self.builtin_source(environment, template, template)

    def builtin_source(self, environment: Environment, template: str, requested: str) -> tuple[str, str, Callable[[], bool]]:
        if self.settings is not None and not self.settings.inherit_builtin:
            raise TemplateNotFound(requested)

        text, filename, uptodate = self.builtin.get_source(environment, template)
        self.selected[requested] = {"source": BUILTIN_NAMESPACE + template, "sha256": sha256(text.encode("utf-8")).hexdigest()}
        return text, filename, uptodate

    def custom_source(self, template: str, path: Path) -> tuple[str, str, Callable[[], bool]]:
        source = path.relative_to(self.settings.root).as_posix()

        try:
            contents = path.read_bytes()
        except OSError as error:
            raise SemanticError("TEMPLATE_PATH", f"Template {source} cannot be read", self.span) from error

        try:
            text = contents.decode("utf-8")
        except UnicodeDecodeError as error:
            raise SemanticError("TEMPLATE_SYNTAX", f"Template {source} is not valid UTF-8", self.span) from error

        family = template_family(template)
        expected = RENDER_MODEL_VERSIONS[family]
        declared = RENDER_MODEL.match(text)

        if declared is None or int(declared.group(1)) != expected:
            raise SemanticError("TEMPLATE_CONTRACT", f"Template {source} must start with {{# polyglue render-model {expected} #}}, the {family} render-model version it is written for", self.span)

        self.selected[template] = {"source": source, "sha256": sha256(contents).hexdigest()}
        return text, source, lambda: True
