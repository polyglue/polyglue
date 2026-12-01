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
from polyglue.template_catalog import builtin_template_ids
from polyglue.template_settings import TemplateSettings

PACKAGE_NAME = re.compile(r"[A-Za-z_][A-Za-z_0-9]*(?:\.[A-Za-z_][A-Za-z_0-9]*)*")
OBJC_PREFIX = re.compile(r"(?:[A-Za-z][A-Za-z0-9_]*)?")
C_PREFIX = re.compile(r"[a-z][a-z0-9]*(?:_[a-z0-9]+)*")
DART_PACKAGE = re.compile(r"[a-z][a-z0-9_]*")
OUTPUT_COMPONENT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]*")
TARGET_KEYS = {"c": {"prefix", "include_prefix"}, "cpp": {"namespace", "naming", "include_prefix"}, "swift": set(), "objc": {"module", "prefix"}, "kotlin": {"package"}, "dart": {"package"}, "wasm": set()}
VERSION = re.compile(r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)")
MAX_MANIFESTS = 256
AFFIX = re.compile(r"[A-Za-z0-9_]*")
INCLUDE_PREFIX = re.compile(r"[a-z0-9][a-z0-9_-]*(?:/[a-z0-9][a-z0-9_-]*){0,7}")


def analyze_source_config(config: Path) -> SourceAnalysis:
    analysis, _, _ = load_source_config(config)
    return analysis


# A project selects every listed module and its dependency closure. A module manifest selects only itself.
def load_source_config(config: Path) -> tuple[SourceAnalysis, dict[tuple[str, ...], SourceManifest], tuple[tuple[str, ...], ...]]:
    config = manifest_path(config)
    document = read_config_yaml(config)

    is_project = isinstance(document, dict) and "modules" in document

    if is_project:
        project = mapping(config, document, "project configuration", {"project", "modules", "compiler"})
        project_limits = parse_limits(config, project)

        if "project" in project:
            metadata = mapping(config, project["project"], "project", {"name", "version"})
            text(config, metadata.get("name"), "project.name")
            parse_version(config, metadata)

        paths = strings(config, project["modules"], "modules")

        if not paths:
            raise config_error(config, "Select at least one source module")

        root_paths = tuple(manifest_path(config.parent / path) for path in paths)
        manifests: dict[Path, SourceManifest] = {}
    else:
        root_paths = (config,)
        manifests = {config: read_module(config, document)}
        project_limits = {}

    pending = list(reversed(root_paths))
    owners: dict[tuple[str, ...], Path] = {}
    modules: dict[tuple[str, ...], SourceModule] = {}

    while pending:
        path = pending.pop()
        manifest = load_manifest(path, manifests)
        owner = owners.setdefault(manifest.name, path)

        if owner != path:
            raise config_error(path, f"Module {'.'.join(manifest.name)} also belongs to {owner}")

        if manifest.name in modules:
            continue

        dependencies = set()

        for dependency_path, expected_version in manifest.dependencies:
            dependency = load_manifest(dependency_path, manifests)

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


def load_manifest(path: Path, manifests: dict[Path, SourceManifest]) -> SourceManifest:
    if path not in manifests:
        if len(manifests) >= MAX_MANIFESTS:
            raise config_error(path, "Configuration exceeds the source module limit")

        manifests[path] = read_module(path, read_config_yaml(path))

    return manifests[path]


def read_module(path: Path, document: ConfigValue) -> SourceManifest:
    config = mapping(path, document, "module configuration", {"module", "sources", "excludes", "dependencies", "targets", "compiler"})
    metadata = mapping(path, config.get("module", {}), "module", {"name", "version"})
    name = module_name(path, metadata)
    version = parse_version(path, metadata)
    sources = strings(path, config.get("sources", ["idl/**/*.idl"]), "sources")
    excludes = strings(path, config.get("excludes", []), "excludes")
    dependencies = mapping(path, config.get("dependencies", {}), "dependencies")
    edges = []

    for alias, entry in dependencies.items():
        dependency = mapping(path, entry, f"dependency {alias}", {"path", "version"})
        relative_path = text(path, dependency.get("path"), "dependency.path")
        dependency_version = parse_version(path, dependency)
        edges.append((manifest_path(path.parent / relative_path), dependency_version))

    targets = mapping(path, config.get("targets", {}), "targets", set(TARGET_KEYS))
    blocks = {target: mapping(path, entry, f"targets.{target}", TARGET_KEYS[target] | {"output", "templates"}) for target, entry in targets.items()}
    outputs = tuple((target, parse_output(path, block["output"], target)) for target, block in blocks.items() if "output" in block)
    c_prefix = setting(path, blocks, "c", "prefix", valid_c_prefix)
    cpp_namespace = setting(path, blocks, "cpp", "namespace", valid_cpp_namespace)
    objc_module = setting(path, blocks, "objc", "module", valid_clang_module)
    objc_prefix = parse_objc_prefix(path, blocks.get("objc", {}))
    kotlin_package = setting(path, blocks, "kotlin", "package", valid_kotlin_package)
    dart_package = setting(path, blocks, "dart", "package", valid_dart_package)
    include_prefixes = {target: prefix for target in ("c", "cpp") if (prefix := setting(path, blocks, target, "include_prefix", valid_include_prefix)) is not None}
    templates = {target: parse_templates(path, block["templates"], target) for target, block in blocks.items() if "templates" in block}

    return SourceManifest(path, tuple(name.split(".")), version, sources, excludes, tuple(edges), tuple(blocks), outputs, c_prefix, cpp_namespace, objc_module, objc_prefix, kotlin_package, dart_package, parse_limits(path, config), naming(path, blocks.get("cpp", {}), "targets.cpp.naming"), include_prefixes, templates)


def naming(path: Path, block: dict[str, ConfigValue], label: str) -> NamingPolicy:
    categories = mapping(path, block.get("naming", {}), label, set(CATEGORIES))
    rules = {}

    for category, value in categories.items():
        key = f"{label}.{category}"
        settings = {"case": value} if isinstance(value, str) else mapping(path, value, key, {"case", "prefix", "suffix"})

        if "case" in settings and settings["case"] not in CASES:
            raise config_error(path, f"{key}.case must be one of {', '.join(CASES)}")

        for affix in ("prefix", "suffix"):
            if affix in settings and (not isinstance(settings[affix], str) or not AFFIX.fullmatch(settings[affix])):
                raise config_error(path, f"{key}.{affix} must contain only ASCII letters, digits and underscores, or be empty")

        rules[category] = NamingRule(settings.get("case"), settings.get("prefix"), settings.get("suffix"))

    return NamingPolicy(rules)


def parse_limits(path: Path, config: dict[str, ConfigValue]) -> dict[str, int]:
    compiler = mapping(path, config.get("compiler", {}), "compiler", {"limits"})
    limits = mapping(path, compiler.get("limits", {}), "compiler.limits", set(LIMIT_KEYS))
    settings = {}

    for key, value in limits.items():
        # Booleans are integers in Python, so they are excluded explicitly.
        if type(value) is not int or value <= 0:
            raise config_error(path, f"compiler.limits.{key} must be a positive integer")

        settings[key] = value

    return settings


def setting(path: Path, blocks: dict[str, dict[str, ConfigValue]], target: str, key: str, valid: Callable[[str], bool]) -> str | None:
    block = blocks.get(target, {})

    if key not in block:
        return None

    label = f"targets.{target}.{key}"
    value = text(path, block[key], label)

    if not valid(value):
        raise config_error(path, f"Invalid {label}: {value}")

    return value


def parse_objc_prefix(path: Path, block: dict[str, ConfigValue]) -> str | None:
    if "prefix" not in block:
        return None

    prefix = block["prefix"]

    if not isinstance(prefix, str) or not OBJC_PREFIX.fullmatch(prefix) or "__" in prefix:
        raise config_error(path, "targets.objc.prefix must be an Objective-C identifier prefix or an empty string")

    return prefix


def parse_output(path: Path, value: ConfigValue, target: str) -> str:
    label = f"targets.{target}.output"
    output = text(path, value, label)
    parts = output.split("/")

    if any(not OUTPUT_COMPONENT.fullmatch(part) or part in {".", ".."} for part in parts):
        raise config_error(path, f"{label} must be a relative path of plain directory names inside the module directory")

    return output


def parse_templates(path: Path, value: ConfigValue, target: str) -> TemplateSettings:
    label = f"targets.{target}.templates"
    block = mapping(path, value, label, {"directory", "overrides", "inherit_builtin"})
    root = path.parent
    directory = template_path(path, block["directory"], f"{label}.directory") if "directory" in block else None

    if directory is not None and not directory.is_dir():
        raise config_error(path, f"{label}.directory must be a directory")

    inherit_builtin = block.get("inherit_builtin", True)

    if not isinstance(inherit_builtin, bool):
        raise config_error(path, f"{label}.inherit_builtin must be true or false")

    overrides = {}
    known = builtin_template_ids()

    for template, file in mapping(path, block.get("overrides", {}), f"{label}.overrides").items():
        if template not in known:
            raise config_error(path, f"{label}.overrides names an unknown template ID: {template}")

        overrides[template] = template_path(path, file, f"{label}.overrides.{template}")

        if not overrides[template].is_file():
            raise config_error(path, f"{label}.overrides.{template} must name a regular file")

    return TemplateSettings(root, directory, overrides, inherit_builtin)


# A template path is relative to the module file and resolves inside the module directory, so neither a parent component nor a symlink can reach elsewhere.
def template_path(path: Path, value: ConfigValue, label: str) -> Path:
    relative = Path(text(path, value, label))

    if relative.is_absolute() or ".." in relative.parts:
        raise config_error(path, f"{label} must be a relative path inside the module directory")

    try:
        resolved = (path.parent / relative).resolve(strict=True)
    except OSError as error:
        raise config_error(path, f"{label} does not exist") from error

    if not resolved.is_relative_to(path.parent.resolve()):
        raise config_error(path, f"{label} must resolve inside the module directory")

    return resolved


def valid_c_prefix(prefix: str) -> bool:
    return C_PREFIX.fullmatch(prefix) is not None and not reserved_c_prefix(prefix)


def valid_include_prefix(prefix: str) -> bool:
    return INCLUDE_PREFIX.fullmatch(prefix) is not None


def valid_kotlin_package(package: str) -> bool:
    return PACKAGE_NAME.fullmatch(package) is not None and package.split(".", 1)[0] not in {"java", "kotlin"}


def valid_dart_package(package: str) -> bool:
    return DART_PACKAGE.fullmatch(package) is not None


def module_name(path: Path, metadata: dict[str, ConfigValue]) -> str:
    if "name" in metadata:
        name = text(path, metadata["name"], "module.name")

        if not valid_module_name(name):
            raise config_error(path, f"Invalid module name: {name}")

        return name

    name = path.parent.name.replace("-", "_")

    if not valid_module_name(name):
        raise config_error(path, f"Cannot derive a module name from the directory {path.parent.name!r}. Set module.name.")

    return name


def valid_module_name(name: str) -> bool:
    return all(valid_identifier(part) for part in name.split("."))


def manifest_path(path: Path) -> Path:
    try:
        resolved = path.resolve(strict=True)
    except OSError as error:
        raise config_error(path, "Cannot resolve the configuration file") from error

    if not resolved.is_file():
        raise config_error(path, "Configuration must be a regular file")

    return resolved


def mapping(path: Path, value: ConfigValue | None, label: str, keys: set[str] | None = None) -> dict[str, ConfigValue]:
    if not isinstance(value, dict):
        raise config_error(path, f"{label} must be a mapping")

    if keys is not None:
        unknown = sorted(value.keys() - keys)

        if unknown:
            raise config_error(path, f"Unknown or unsupported {label} keys: {', '.join(unknown)}")

    return value


def text(path: Path, value: ConfigValue | None, label: str) -> str:
    if not isinstance(value, str) or not value or "\x00" in value:
        raise config_error(path, f"{label} must be a nonempty string")

    return value


def strings(path: Path, value: ConfigValue, label: str) -> tuple[str, ...]:
    if not isinstance(value, list):
        raise config_error(path, f"{label} must be a list")

    return tuple(text(path, item, label) for item in value)


def parse_version(path: Path, metadata: dict[str, ConfigValue]) -> str | None:
    if "version" not in metadata:
        return None

    version = text(path, metadata["version"], "version")

    if not VERSION.fullmatch(version):
        raise config_error(path, "Version must use MAJOR.MINOR.PATCH")

    return version
