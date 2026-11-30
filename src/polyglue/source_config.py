import re
from pathlib import Path

from polyglue.config_yaml import ConfigValue, config_error, read_config_yaml
from polyglue.native_names import valid_clang_module, valid_cpp_namespace
from polyglue.parser import valid_identifier
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_frontend import analyze_sources
from polyglue.source_manifest import SourceManifest
from polyglue.source_module import SourceModule

_PACKAGE_NAME = re.compile(r"[A-Za-z_][A-Za-z_0-9]*(?:\.[A-Za-z_][A-Za-z_0-9]*)*")
_OBJC_PREFIX = re.compile(r"(?:[A-Za-z][A-Za-z0-9_]*)?")
_VERSION = re.compile(r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)")
_MAX_MANIFESTS = 256


def analyze_source_config(config: Path) -> SourceAnalysis:
    analysis, _ = load_source_config(config)
    return analysis


def load_source_config(config: Path) -> tuple[SourceAnalysis, dict[tuple[str, ...], SourceManifest]]:
    config = _manifest_path(config)
    document = read_config_yaml(config)

    if isinstance(document, dict) and "modules" in document:
        project = _mapping(config, document, "project configuration", {"project", "modules"})

        if "project" in project:
            metadata = _mapping(config, project["project"], "project", {"name", "version"})
            _text(config, metadata.get("name"), "project.name")
            _version(config, metadata)

        paths = _strings(config, project["modules"], "modules")

        if not paths:
            raise config_error(config, "Select at least one source module")

        root_paths = tuple(_manifest_path(config.parent / path) for path in paths)
        manifests: dict[Path, SourceManifest] = {}
    else:
        root_paths = (config,)
        manifests = {config: _read_module(config, document)}

    pending = list(reversed(root_paths))
    owners: dict[tuple[str, ...], Path] = {}
    modules: dict[tuple[str, ...], SourceModule] = {}

    while pending:
        path = pending.pop()
        manifest = _load_manifest(path, manifests)
        owner = owners.setdefault(manifest.name, path)

        if owner != path:
            raise config_error(path, f"Module {'.'.join(manifest.name)} also belongs to {owner}")

        if manifest.name in modules:
            continue

        dependencies = set()

        for dependency_path, expected_version in manifest.dependencies:
            dependency = _load_manifest(dependency_path, manifests)

            if expected_version is not None and expected_version != dependency.version:
                raise config_error(path, f"Dependency {'.'.join(dependency.name)} requires version {expected_version}; found {dependency.version or 'unversioned'}")

            dependencies.add(dependency.name)
            pending.append(dependency_path)

        modules[manifest.name] = SourceModule(path, frozenset(dependencies), manifest.sources, manifest.excludes)

    analysis = analyze_sources(modules, (manifests[path].name for path in root_paths))
    return analysis, {name: manifests[path] for name, path in owners.items()}


def _load_manifest(path: Path, manifests: dict[Path, SourceManifest]) -> SourceManifest:
    if path not in manifests:
        if len(manifests) >= _MAX_MANIFESTS:
            raise config_error(path, "Configuration exceeds the source module limit")

        manifests[path] = _read_module(path, read_config_yaml(path))

    return manifests[path]


def _read_module(path: Path, document: ConfigValue) -> SourceManifest:
    config = _mapping(path, document, "module configuration", {"module", "sources", "excludes", "dependencies", "targets"})
    metadata = _mapping(path, config.get("module", {}), "module", {"name", "version"})
    name = _module_name(path, metadata)
    version = _version(path, metadata)
    sources = _strings(path, config.get("sources", ["idl/**/*.idl"]), "sources")
    excludes = _strings(path, config.get("excludes", []), "excludes")
    dependencies = _mapping(path, config.get("dependencies", {}), "dependencies")
    edges = []

    for alias, entry in dependencies.items():
        dependency = _mapping(path, entry, f"dependency {alias}", {"mode", "path", "version"})

        if dependency.get("mode") != "source":
            raise config_error(path, f"Dependency {alias} requires mode: source for source analysis")

        relative_path = _text(path, dependency.get("path"), "dependency.path")
        dependency_version = _version(path, dependency)
        edges.append((_manifest_path(path.parent / relative_path), dependency_version))

    targets = _mapping(path, config.get("targets", {}), "targets", {"cpp", "kotlin", "objc"})
    cpp = _mapping(path, targets.get("cpp", {}), "targets.cpp", {"namespace"})
    kotlin = _mapping(path, targets.get("kotlin", {}), "targets.kotlin", {"package"})
    objc = _mapping(path, targets.get("objc", {}), "targets.objc", {"module", "prefix"})
    package = None
    cpp_namespace = None
    objc_module = None
    objc_prefix = None

    if "package" in kotlin:
        package = _text(path, kotlin["package"], "targets.kotlin.package")

        if not _PACKAGE_NAME.fullmatch(package) or package.split(".", 1)[0] in {"java", "kotlin"}:
            raise config_error(path, f"Invalid Kotlin package: {package}")

    if "namespace" in cpp:
        cpp_namespace = _text(path, cpp["namespace"], "targets.cpp.namespace")

        if not valid_cpp_namespace(cpp_namespace):
            raise config_error(path, f"Invalid C++ namespace: {cpp_namespace}")

    if "module" in objc:
        objc_module = _text(path, objc["module"], "targets.objc.module")

        if not valid_clang_module(objc_module):
            raise config_error(path, f"Invalid Objective-C module: {objc_module}")

    if "prefix" in objc:
        prefix = objc["prefix"]

        if not isinstance(prefix, str) or not _OBJC_PREFIX.fullmatch(prefix) or "__" in prefix:
            raise config_error(path, "targets.objc.prefix must be an Objective-C identifier prefix or an empty string")

        objc_prefix = prefix

    return SourceManifest(tuple(name.split(".")), version, sources, excludes, tuple(edges), package, cpp_namespace, objc_module, objc_prefix)


def _module_name(path: Path, metadata: dict[str, ConfigValue]) -> str:
    if "name" in metadata:
        name = _text(path, metadata["name"], "module.name")

        if not _valid_module_name(name):
            raise config_error(path, f"Invalid module name: {name}")

        return name

    name = path.parent.name.replace("-", "_")

    if not _valid_module_name(name):
        raise config_error(path, f"Cannot derive a module name from the directory {path.parent.name!r}. Set module.name.")

    return name


def _valid_module_name(name: str) -> bool:
    return all(valid_identifier(part) for part in name.split("."))


def _manifest_path(path: Path) -> Path:
    try:
        resolved = path.resolve(strict=True)
    except OSError as error:
        raise config_error(path, "Cannot resolve the configuration file") from error

    if not resolved.is_file():
        raise config_error(path, "Configuration must be a regular file")

    return resolved


def _mapping(path: Path, value: ConfigValue | None, label: str, keys: set[str] | None = None) -> dict[str, ConfigValue]:
    if not isinstance(value, dict):
        raise config_error(path, f"{label} must be a mapping")

    if keys is not None:
        unknown = sorted(value.keys() - keys)

        if unknown:
            raise config_error(path, f"Unknown or unsupported {label} keys: {', '.join(unknown)}")

    return value


def _text(path: Path, value: ConfigValue | None, label: str) -> str:
    if not isinstance(value, str) or not value or "\x00" in value:
        raise config_error(path, f"{label} must be a nonempty string")

    return value


def _strings(path: Path, value: ConfigValue, label: str) -> tuple[str, ...]:
    if not isinstance(value, list):
        raise config_error(path, f"{label} must be a list")

    return tuple(_text(path, item, label) for item in value)


def _version(path: Path, metadata: dict[str, ConfigValue]) -> str | None:
    if "version" not in metadata:
        return None

    version = _text(path, metadata["version"], "version")

    if not _VERSION.fullmatch(version):
        raise config_error(path, "Version must use MAJOR.MINOR.PATCH")

    return version
