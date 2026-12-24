from dataclasses import dataclass, field
from pathlib import Path

from polyglue.config_document import ConfigDocument
from polyglue.dart_implementations import DartImplementations
from polyglue.external_formatter import ExternalFormatter
from polyglue.external_type import ExternalType
from polyglue.file_header import FileHeader
from polyglue.formatting import Formatting
from polyglue.invocation import Invocation
from polyglue.naming_policy import NamingPolicy
from polyglue.native_names import module_file_stem
from polyglue.objc_swift_names import ObjcSwiftNames
from polyglue.real_path import real_path
from polyglue.template_settings import TemplateSettings


@dataclass(frozen=True, slots=True)
class SourceManifest:
    path: Path
    name: tuple[str, ...]
    version: str | None
    sources: tuple[str, ...]
    excludes: tuple[str, ...]
    dependencies: tuple[tuple[Path, str | None], ...]
    targets: tuple[str, ...]
    outputs: tuple[tuple[str, str], ...]
    c_prefix: str | None
    cpp_namespace: str | None
    objc_module: str | None
    objc_prefix: str | None
    kotlin_package: str | None
    dart_package: str | None
    limits: dict[str, int]
    naming: dict[str, NamingPolicy]
    include_prefixes: dict[str, str]
    templates: dict[str, TemplateSettings]
    aliases: tuple[str, ...]
    document: ConfigDocument
    kotlin_min_sdk: int
    swift_module: str | None
    wasm_module: str | None = None
    javascript_module: str | None = None
    typescript_module: str | None = None
    # The TypeScript declarations are part of the JavaScript package, unless the YAML gives TypeScript a package of its own.
    shares_declarations: bool = False
    file_headers: dict[str, FileHeader] = field(default_factory=dict)
    python_package: str | None = None
    java_package: str | None = None
    # The JVM target that owns the models: java when both JVM targets are declared, unless the YAML chooses kotlin.
    kotlin_model_source: str = "kotlin"
    csharp_namespace: str | None = None
    csharp_assembly: str | None = None
    dart_integer_profile: str = "portable"
    objc_swift_names: ObjcSwiftNames = field(default_factory=ObjcSwiftNames)
    formatting: dict[str, Formatting] = field(default_factory=dict)
    formatters: dict[str, ExternalFormatter] = field(default_factory=dict)
    dart_web: bool = False
    # The libraries the generated JavaScript and Dart import the implementation classes the IDL names from.
    wasm_implementations: str | None = None
    dart_implementations: DartImplementations | None = None
    flutter_package: str | None = None
    # The app binary the module YAML declares, and once the configuration is loaded, the binary every module of the invocation compiles into.
    declared_binary: str | None = None
    binary: str = ""
    invocation: Invocation = field(default_factory=Invocation)
    # The types the module adds from external type descriptors.
    external_types: tuple[ExternalType, ...] = ()

    def output(self, target: str) -> str:
        return dict(self.outputs).get(target, f"generated/{target}")

    # The npm packages of the module. JavaScript and TypeScript share one by default.
    @property
    def esm_packages(self) -> dict[str, str]:
        names = {"javascript": self.javascript_module, "typescript": self.typescript_module}
        return {target: name or module_file_stem(self.name) for target, name in names.items() if target in self.targets and not (target == "typescript" and self.shares_declarations)}

    # The targets that write a bundle of their own.
    @property
    def generated_targets(self) -> tuple[str, ...]:
        return tuple(target for target in self.targets if target != "typescript" or not self.shares_declarations)

    # The specifier that generated JavaScript of the target imports this module by.
    def esm_specifier(self, target: str) -> str:
        packages = self.esm_packages

        if not packages:
            return self.wasm_module or module_file_stem(self.name)

        return packages.get(target) or next(iter(packages.values()))

    # The absolute folder a target is written to, which another bundle names by a relative path.
    def folder(self, target: str) -> Path:
        return real_path(self.path.parent.joinpath(*self.output(target).split("/")))
