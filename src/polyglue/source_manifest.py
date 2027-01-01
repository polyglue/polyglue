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
    templates: dict[str, TemplateSettings]
    aliases: tuple[str, ...]
    document: ConfigDocument
    swift_module: str | None
    wasm_module: str | None = None
    file_headers: dict[str, FileHeader] = field(default_factory=dict)
    python_package: str | None = None
    java_package: str | None = None
    # The JVM target that owns the models: java when both JVM targets are declared, unless the YAML chooses kotlin.
    kotlin_model_source: str = "kotlin"
    # The JVM targets whose records and variants implement android.os.Parcelable.
    parcelable: frozenset[str] = frozenset()
    csharp_namespace: str | None = None
    dart_integer_profile: str = "portable"
    objc_swift_names: ObjcSwiftNames = field(default_factory=ObjcSwiftNames)
    # Whether an Objective-C class that the app only calls also starts its async operations as calls it can cancel.
    objc_cancellable: bool = False
    formatting: dict[str, Formatting] = field(default_factory=dict)
    formatters: dict[str, ExternalFormatter] = field(default_factory=dict)
    dart_web: bool = False
    # The libraries the generated JavaScript and Dart import the implementation classes the IDL names from.
    wasm_implementations: str | None = None
    dart_implementations: DartImplementations | None = None
    # The app binary the module YAML declares, and once the configuration is loaded, the binary every module of the invocation compiles into.
    declared_binary: str | None = None
    binary: str = ""
    invocation: Invocation = field(default_factory=Invocation)
    # The types the module adds from external type descriptors.
    external_types: tuple[ExternalType, ...] = ()

    def output(self, target: str) -> str:
        explicit = dict(self.outputs).get(target)

        if explicit is not None:
            return explicit

        # A module name has no hyphen, so the folders of two modules never match, and no folder is inside another one.
        return "generated" if self.invocation.output is None else f"{self.invocation.output}/{'-'.join(self.name)}"

    # The folder an output path starts from: the module, or the project that gathers the code of its modules.
    def output_root(self, target: str) -> Path:
        return self.invocation.root if target not in dict(self.outputs) and self.invocation.output is not None else self.path.parent

    # The absolute folder a target is written to, which holds one folder per language. The targets of a module share it unless the YAML gives one of them its own.
    def folder(self, target: str) -> Path:
        return real_path(self.output_root(target).joinpath(*self.output(target).split("/")))
