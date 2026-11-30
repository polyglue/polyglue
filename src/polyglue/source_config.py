import re
from collections.abc import Callable
from pathlib import Path

from polyglue.compiler_limits import LIMIT_KEYS, CompilerLimits
from polyglue.config_yaml import ConfigValue, config_error, read_config_yaml
from polyglue.naming_policy import CASES, CATEGORIES, NamingPolicy
from polyglue.naming_rule import NamingRule
from polyglue.native_names import reserved_c_prefix, valid_clang_module, valid_cpp_namespace
from polyglue.parser import valid_identifier
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_frontend import analyze_sources
from polyglue.source_manifest import SourceManifest
from polyglue.source_module import SourceModule

_PACKAGE_NAME = re.compile(r"[A-Za-z_][A-Za-z_0-9]*(?:\.[A-Za-z_][A-Za-z_0-9]*)*")
_OBJC_PREFIX = re.compile(r"(?:[A-Za-z][A-Za-z0-9_]*)?")
_C_PREFIX = re.compile(r"[a-z][a-z0-9]*(?:_[a-z0-9]+)*")
_DART_PACKAGE = re.compile(r"[a-z][a-z0-9_]*")
_OUTPUT_COMPONENT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]*")
_TARGET_KEYS = {"c": {"prefix", "include_prefix"}, "cpp": {"namespace", "naming", "include_prefix"}, "swift": set(), "objc": {"module", "prefix"}, "kotlin": {"package"}, "dart": {"package"}, "wasm": set()}
_VERSION = re.compile(r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)")
_MAX_MANIFESTS = 256
_AFFIX = re.compile(r"[A-Za-z0-9_]*")
_INCLUDE_PREFIX = re.compile(r"[a-z0-9][a-z0-9_-]*(?:/[a-z0-9][a-z0-9_-]*){0,7}")


def analyze_source_config(config: Path) -> SourceAnalysis:
    analysis, _, _ = load_source_config(config)
    return analysis


# A project selects every listed module and its dependency closure. A module manifest selects only itself.
def load_source_config(config: Path) -> tuple[SourceAnalysis, dict[tuple[str, ...], SourceManifest], tuple[tuple[str, ...], ...]]:
    config = _manifest_path(config)
    document = read_config_yaml(config)

    is_project = isinstance(document, dict) and "modules" in document

    if is_project:
        project = _mapping(config, document, "project configuration", {"project", "modules", "compiler"})
        project_limits = _limits(config, project)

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
        project_limits = {}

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

    roots = tuple(dict.fromkeys(manifests[path].name for path in root_paths))
    limits = CompilerLimits().tighten(project_limits)

    for path in sorted(owners.values()):
        limits = limits.tighten(manifests[path].limits)

    analysis = analyze_sources(modules, roots, limits)
    selected = tuple(sorted(owners)) if is_project else roots
    return analysis, {name: manifests[path] for name, path in owners.items()}, selected


def _load_manifest(path: Path, manifests: dict[Path, SourceManifest]) -> SourceManifest:
    if path not in manifests:
        if len(manifests) >= _MAX_MANIFESTS:
            raise config_error(path, "Configuration exceeds the source module limit")

        manifests[path] = _read_module(path, read_config_yaml(path))

    return manifests[path]


def _read_module(path: Path, document: ConfigValue) -> SourceManifest:
    config = _mapping(path, document, "module configuration", {"module", "sources", "excludes", "dependencies", "targets", "compiler"})
    metadata = _mapping(path, config.get("module", {}), "module", {"name", "version"})
    name = _module_name(path, metadata)
    version = _version(path, metadata)
    sources = _strings(path, config.get("sources", ["idl/**/*.idl"]), "sources")
    excludes = _strings(path, config.get("excludes", []), "excludes")
    dependencies = _mapping(path, config.get("dependencies", {}), "dependencies")
    edges = []

    for alias, entry in dependencies.items():
        dependency = _mapping(path, entry, f"dependency {alias}", {"path", "version"})
        relative_path = _text(path, dependency.get("path"), "dependency.path")
        dependency_version = _version(path, dependency)
        edges.append((_manifest_path(path.parent / relative_path), dependency_version))

    targets = _mapping(path, config.get("targets", {}), "targets", set(_TARGET_KEYS))
    blocks = {target: _mapping(path, entry, f"targets.{target}", _TARGET_KEYS[target] | {"output"}) for target, entry in targets.items()}
    outputs = tuple((target, _output(path, block["output"], target)) for target, block in blocks.items() if "output" in block)
    c_prefix = _setting(path, blocks, "c", "prefix", _valid_c_prefix)
    cpp_namespace = _setting(path, blocks, "cpp", "namespace", valid_cpp_namespace)
    objc_module = _setting(path, blocks, "objc", "module", valid_clang_module)
    objc_prefix = _objc_prefix(path, blocks.get("objc", {}))
    kotlin_package = _setting(path, blocks, "kotlin", "package", _valid_kotlin_package)
    dart_package = _setting(path, blocks, "dart", "package", _valid_dart_package)
    include_prefixes = {target: prefix for target in ("c", "cpp") if (prefix := _setting(path, blocks, target, "include_prefix", _valid_include_prefix)) is not None}

    return SourceManifest(path, tuple(name.split(".")), version, sources, excludes, tuple(edges), tuple(blocks), outputs, c_prefix, cpp_namespace, objc_module, objc_prefix, kotlin_package, dart_package, _limits(path, config), _naming(path, blocks.get("cpp", {}), "targets.cpp.naming"), include_prefixes)


def _naming(path: Path, block: dict[str, ConfigValue], label: str) -> NamingPolicy:
    categories = _mapping(path, block.get("naming", {}), label, set(CATEGORIES))
    rules = {}

    for category, value in categories.items():
        key = f"{label}.{category}"
        settings = {"case": value} if isinstance(value, str) else _mapping(path, value, key, {"case", "prefix", "suffix"})

        if "case" in settings and settings["case"] not in CASES:
            raise config_error(path, f"{key}.case must be one of {', '.join(CASES)}")

        for affix in ("prefix", "suffix"):
            if affix in settings and (not isinstance(settings[affix], str) or not _AFFIX.fullmatch(settings[affix])):
                raise config_error(path, f"{key}.{affix} must contain only ASCII letters, digits and underscores, or be empty")

        rules[category] = NamingRule(settings.get("case"), settings.get("prefix"), settings.get("suffix"))

    return NamingPolicy(rules)


def _limits(path: Path, config: dict[str, ConfigValue]) -> dict[str, int]:
    compiler = _mapping(path, config.get("compiler", {}), "compiler", {"limits"})
    limits = _mapping(path, compiler.get("limits", {}), "compiler.limits", set(LIMIT_KEYS))
    settings = {}

    for key, value in limits.items():
        # Booleans are integers in Python, so they are excluded explicitly.
        if type(value) is not int or value <= 0:
            raise config_error(path, f"compiler.limits.{key} must be a positive integer")

        settings[key] = value

    return settings


def _setting(path: Path, blocks: dict[str, dict[str, ConfigValue]], target: str, key: str, valid: Callable[[str], bool]) -> str | None:
    block = blocks.get(target, {})

    if key not in block:
        return None

    label = f"targets.{target}.{key}"
    value = _text(path, block[key], label)

    if not valid(value):
        raise config_error(path, f"Invalid {label}: {value}")

    return value


def _objc_prefix(path: Path, block: dict[str, ConfigValue]) -> str | None:
    if "prefix" not in block:
        return None

    prefix = block["prefix"]

    if not isinstance(prefix, str) or not _OBJC_PREFIX.fullmatch(prefix) or "__" in prefix:
        raise config_error(path, "targets.objc.prefix must be an Objective-C identifier prefix or an empty string")

    return prefix


def _output(path: Path, value: ConfigValue, target: str) -> str:
    label = f"targets.{target}.output"
    output = _text(path, value, label)
    parts = output.split("/")

    if any(not _OUTPUT_COMPONENT.fullmatch(part) or part in {".", ".."} for part in parts):
        raise config_error(path, f"{label} must be a relative path of plain directory names inside the module directory")

    return output


def _valid_c_prefix(prefix: str) -> bool:
    return _C_PREFIX.fullmatch(prefix) is not None and not reserved_c_prefix(prefix)


def _valid_include_prefix(prefix: str) -> bool:
    return _INCLUDE_PREFIX.fullmatch(prefix) is not None


def _valid_kotlin_package(package: str) -> bool:
    return _PACKAGE_NAME.fullmatch(package) is not None and package.split(".", 1)[0] not in {"java", "kotlin"}


def _valid_dart_package(package: str) -> bool:
    return _DART_PACKAGE.fullmatch(package) is not None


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
