from collections.abc import Mapping
from os.path import relpath
from pathlib import Path

from polyglue.dart_profile import DartProfile
from polyglue.flutter_profile import FlutterProfile
from polyglue.semantic_error import SemanticError
from polyglue.source_manifest import SourceManifest
from polyglue.source_span import SourceSpan

SUPPORT_PACKAGES = frozenset({"polyglue_flutter", "polyglue_support"})
# The folders of a JVM bundle that hold the sources of the support. Every bundle holds its generated sources in a folder named after its language.
JVM_SUPPORT = {"java": ("support/java", "support/jvm"), "kotlin": ("support/kotlin", "support/jvm")}


# Plans the Flutter plugins of one invocation: which module owns the one support plugin of the app, and the JVM sources that plugin compiles on Android. The Kotlin support is internal to its Gradle module, so one Android library compiles it with the sources of every module.
class FlutterPlugins:
    def __init__(self, manifests: Mapping[tuple[str, ...], SourceManifest], selected: tuple[tuple[str, ...], ...], span: SourceSpan) -> None:
        self.manifests = manifests
        self.span = span
        self.modules = {manifest.path: name for name, manifest in manifests.items()}
        self.project = set(manifests) == set(selected)

    def profile(self, manifest: SourceManifest, dart: DartProfile, folder: Path) -> FlutterProfile:
        owner = self.owner(manifest)
        support = folder if owner == manifest.name else self.manifests[owner].folder("flutter")
        generating = [(language, module) for language in JVM_SUPPORT for _, module in sorted(self.manifests.items()) if language in module.targets]

        return FlutterProfile(
            package=self.package(manifest, dart),
            dart_package=dart.package,
            dart=self.relative(manifest.folder("dart") / "dart", folder / "flutter"),
            support=self.relative(support / "flutter-support", folder / "flutter"),
            owns_support=owner == manifest.name,
            version=manifest.version,
            sources=tuple(self.relative(path, folder / "flutter-support/android") for path in self.sources(generating)),
            min_sdk=max((module.kotlin_min_sdk for _, module in generating), default=0),
        )

    # A module without Flutter dependencies owns a support plugin, and every other module reaches the ones its dependencies own. One app has one app binary, so a project uses the first of them by name. A module generated on its own uses the plugin its dependency generated, which cannot compile the JVM sources of this module.
    def owner(self, manifest: SourceManifest) -> tuple[str, ...]:
        owners = set().union(*(self.owners(name) for name in self.manifests))
        owner = min(owners)

        if self.project:
            return owner

        if len(owners) != 1:
            raise SemanticError("FLUTTER_SUPPORT", "The Flutter plugins this module depends on use different support plugins. Generate the modules from one project file", self.span)

        if owner != manifest.name and JVM_SUPPORT.keys() & set(manifest.targets):
            raise SemanticError("FLUTTER_SUPPORT", f"The support plugin of module {'.'.join(owner)} does not compile the Java and Kotlin sources of {'.'.join(manifest.name)}. Generate the modules from one project file", self.span)

        return owner

    def owners(self, name: tuple[str, ...]) -> set[tuple[str, ...]]:
        reached = set().union(*(self.owners(self.modules[path]) for path, _ in self.manifests[name].dependencies))
        own = {name} if "flutter" in self.manifests[name].targets else set()
        return reached or own

    # Bundles of one generator carry the same support, so the first one that has a support folder supplies it.
    @staticmethod
    def sources(generating: list[tuple[str, SourceManifest]]) -> list[Path]:
        support: dict[str, Path] = {}

        for language, module in generating:
            for path in JVM_SUPPORT[language]:
                support.setdefault(path, module.folder(language) / path)

        return [*support.values(), *(module.folder(language) / language for language, module in generating)]

    @staticmethod
    def package(manifest: SourceManifest, dart: DartProfile) -> str:
        package = manifest.flutter_package or f"{dart.package}_flutter"

        if package in SUPPORT_PACKAGES | {dart.package}:
            raise manifest.document.error("CONFIG_VALUE", f"targets.flutter.package must differ from the Dart package and the PolyGlue support packages: {package}", "targets.flutter.package")

        return package

    @staticmethod
    def relative(path: Path, start: Path) -> str:
        return Path(relpath(path, start)).as_posix()
