import keyword
import re
from collections.abc import Callable, Mapping
from dataclasses import replace
from pathlib import Path

from polyglue.compiler_limits import LIMIT_KEYS, CompilerLimits
from polyglue.config_document import ConfigDocument, ConfigValue
from polyglue.config_yaml import config_error, read_config_yaml
from polyglue.dart_implementations import DartImplementations
from polyglue.external_adapter import ExternalAdapter
from polyglue.external_formatter import ExternalFormatter
from polyglue.external_target import ExternalTarget
from polyglue.external_type import ExternalType
from polyglue.file_header import KEYS as HEADER_KEYS
from polyglue.file_header import FileHeader
from polyglue.formatting import BRACE_STYLES, INDENT_STYLES, LINE_ENDINGS, OPTION_TARGETS, QUOTE_MARKS, Formatting
from polyglue.formatting import KEYS as FORMATTING_KEYS
from polyglue.invocation import Invocation
from polyglue.language_names import valid_dart_package, valid_java_package, valid_kotlin_package, valid_swift_module
from polyglue.name_words import NAME_WORDS, NameWords
from polyglue.naming_policy import CASES, CATEGORIES, CPP_DEFAULTS, CSHARP_DEFAULTS, DART_DEFAULTS, FILE_CASES, FILES, JVM_DEFAULTS, LABEL_POLICIES, PYTHON_DEFAULTS, SWIFT_DEFAULTS, NamingPolicy
from polyglue.naming_rule import NamingRule
from polyglue.native_names import module_file_stem, reserved_c_prefix, valid_clang_module, valid_cpp_namespace
from polyglue.objc_swift_names import ObjcSwiftNames
from polyglue.parser import valid_identifier
from polyglue.real_path import real_path
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_frontend import analyze_sources
from polyglue.source_manifest import SourceManifest
from polyglue.source_module import SourceModule
from polyglue.template_catalog import builtin_template_ids
from polyglue.template_settings import TemplateSettings

OBJC_PREFIX = re.compile(r"(?:[A-Za-z][A-Za-z0-9_]*)?")
C_PREFIX = re.compile(r"[a-z][a-z0-9]*(?:_[a-z0-9]+)*")
PYTHON_PACKAGE = re.compile(r"[a-z][a-z0-9]*(?:_[a-z0-9]+)*")
TARGET_DEFAULTS = {"swift": SWIFT_DEFAULTS, "python": PYTHON_DEFAULTS, "csharp": CSHARP_DEFAULTS, "dart": DART_DEFAULTS, "kotlin": JVM_DEFAULTS, "java": JVM_DEFAULTS}
# An assembly name is also the file stem of the compiled program or library.
CSHARP_ASSEMBLY = re.compile(r"[A-Za-z][A-Za-z0-9_-]{0,63}(?:\.[A-Za-z][A-Za-z0-9_-]{0,63}){0,7}")
CSHARP_NAMESPACE = re.compile(r"[A-Z][A-Za-z0-9]*(?:\.[A-Z][A-Za-z0-9]*)*")
BINARY_NAME = re.compile(r"[a-z][a-z0-9]*(?:_[a-z0-9]+)*")
OUTPUT_COMPONENT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]*")
DEFAULT_MIN_SDK = 26
MIN_SDK_FLOOR = 21
# Dart maps int64 to BigInt by default so the API is the same on every platform. The native profile is an explicit opt-in for native-only packages.
DART_INTEGER_PROFILES = frozenset({"portable", "native"})
MODEL_SOURCES = frozenset({"java", "kotlin"})

TARGET_KEYS = {
    "c": {"file_header", "include_prefix", "naming", "prefix"},
    "cpp": {"file_header", "include_prefix", "namespace", "naming"},
    "swift": {"argument_labels", "file_header", "module", "naming"},
    "objc": {"file_header", "include_prefix", "module", "naming", "prefix", "swift_names"},
    "java": {"file_header", "include_prefix", "naming", "package"},
    "kotlin": {"file_header", "include_prefix", "min_sdk", "model_source", "naming", "package"},
    "dart": {"file_header", "implementations", "include_prefix", "integer_profile", "naming", "package", "web"},
    "flutter": {"file_header", "package"},
    "wasm": {"file_header", "implementations", "include_prefix", "module", "naming"},
    "javascript": {"file_header", "module"},
    "typescript": {"file_header", "implementation_source", "module"},
    "python": {"file_header", "naming", "package"},
    "csharp": {"assembly", "file_header", "namespace", "naming"},
}
# The targets whose public names follow a naming policy. C names come only from @c.name and the C ABI rules.
NAMED_TARGETS = ("cpp", "swift", "objc", "java", "kotlin", "dart", "wasm", "python", "csharp")
NAMING_KEYS = frozenset({*CATEGORIES, FILES, "acronyms"})
# The targets whose toolchain takes a name from the file, so the file names cannot change.
FIXED_FILE_NAMES = {"java": "Java requires every public type in a file with its own name", "python": "Python imports a module by the name of its file"}
# The targets that package the bindings of another target, whose external types they reach through it.
PACKAGE_TARGETS = frozenset({"flutter", "javascript", "typescript"})
IMPLEMENTATION_SOURCES = frozenset({"javascript", "typescript"})
VERSION = re.compile(r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)")
EXTERNAL_KEYS = frozenset({"schema_version", "name", "version", "representation", "semantics", "ownership", "targets"})
# A value type is carried by value, and a resource is an owned reference to an interface.
EXTERNAL_OWNERSHIP = {"value": "value", "resource": "owned"}
EXTERNAL_NAME = re.compile(r"[A-Z][A-Za-z0-9]*")
# C, C++ and Objective-C name the headers a host type needs, and every other target names the imports.
EXTERNAL_INCLUDE_TARGETS = frozenset({"c", "cpp", "objc"})
HOST_TYPE = re.compile(r"[A-Za-z][A-Za-z0-9_]*(?:(?:::|\.)[A-Za-z][A-Za-z0-9_]*)*")
HOST_REFERENCE = re.compile(r"[A-Za-z0-9_@.:+-]+(?:/[A-Za-z0-9_@.:+-]+)*")
MAX_MANIFESTS = 256
AFFIX = re.compile(r"[A-Za-z0-9_]*")
ACRONYM = re.compile(r"[A-Za-z][A-Za-z0-9]{1,31}")
NPM_PACKAGE = re.compile(r"(?:@[a-z0-9][a-z0-9._-]*/)?[a-z0-9][a-z0-9._-]*")
DART_PUBSPEC_NAME = re.compile(r"^name:[ \t]+(?P<quote>['\"]?)(?P<name>[a-z][a-z0-9_]*)(?P=quote)(?:[ \t]+#.*|[ \t]*)$", re.MULTILINE)
INCLUDE_PREFIX = re.compile(r"[a-z0-9][a-z0-9_-]*(?:/[a-z0-9][a-z0-9_-]*){0,7}")


def analyze_source_config(config: Path) -> SourceAnalysis:
    analysis, _, _ = load_source_config(config)
    return analysis


# A project selects every listed module and its dependency closure. A module manifest selects only itself.
def load_source_config(config: Path) -> tuple[SourceAnalysis, dict[tuple[str, ...], SourceManifest], tuple[tuple[str, ...], ...]]:
    config = manifest_path(config)
    document = read_config_yaml(config)

    is_project = isinstance(document.value, dict) and "modules" in document.value

    if is_project:
        project = mapping(document, document.value, "project configuration", {"project", "modules", "compiler"})
        project_limits = parse_limits(document, project)

        metadata = mapping(document, project.get("project", {}), "project", {"name", "version", "binary"})
        project_name = text(document, metadata["name"], "project.name") if "name" in metadata else None
        parse_version(document, metadata, "project")
        declared = parse_binary(document, metadata, "project.binary")
        paths = strings(document, project["modules"], "modules")

        if not paths:
            raise document.error("CONFIG_VALUE", "Select at least one source module", "modules")

        root_paths = tuple(manifest_path(config.parent / path) for path in paths)
        manifests: dict[Path, SourceManifest] = {}
    else:
        root_paths = (config,)
        manifests = {config: read_module(document)}
        project_limits = {}
        project_name = None
        declared = manifests[config].declared_binary

    pending = list(reversed(root_paths))
    owners: dict[tuple[str, ...], Path] = {}
    modules: dict[tuple[str, ...], SourceModule] = {}

    while pending:
        path = pending.pop()
        manifest = load_manifest(path, manifests)
        owner = owners.setdefault(manifest.name, path)

        if owner != path:
            raise manifest.document.error("CONFIG_MODULE_CONFLICT", f"Module {'.'.join(manifest.name)} also belongs to {owner}", "module.name")

        if manifest.name in modules:
            continue

        dependencies = set()

        for alias, (dependency_path, expected_version) in zip(manifest.aliases, manifest.dependencies, strict=True):
            dependency = load_manifest(dependency_path, manifests)

            if expected_version is not None and expected_version != dependency.version:
                raise manifest.document.error("CONFIG_DEPENDENCY_VERSION", f"Dependency {'.'.join(dependency.name)} requires version {expected_version}; found {dependency.version or 'unversioned'}", f"dependencies.{alias}.version")

            dependencies.add(dependency.name)
            pending.append(dependency_path)

        modules[manifest.name] = SourceModule(path, frozenset(dependencies), manifest.sources, manifest.excludes)

    # The app binary is named once: in the project YAML, or in the module YAML that is generated. Every other module compiles into it.
    for path in sorted(owners.values()):
        manifest = manifests[path]

        if manifest.declared_binary is not None and (is_project or path != config):
            raise manifest.document.error("CONFIG_VALUE", "Name the app binary only in project.binary" if is_project else "Name the app binary only in the module YAML that is generated", "module.binary")

    binary = declared or default_binary(document, project_name, manifests[root_paths[0]].name)
    graph = {name: module.dependencies for name, module in modules.items()}
    implementations = {name: manifests[path].dart_implementations for name, path in owners.items()}
    invocation = Invocation({name: manifests[path].document for name, path in owners.items()}, tuple(manifests[path].name for path in root_paths), graph, implementations)
    # On Windows a .NET assembly and the app binary are both a DLL named after their stem, so one would replace the other.
    for manifest in manifests.values():
        if manifest.csharp_assembly is not None and manifest.csharp_assembly.lower() == binary.lower():
            raise manifest.document.error("CONFIG_VALUE", f"The app binary is also named {binary}. Give targets.csharp.assembly another name", "targets.csharp.assembly")

    owners_binary = {name: replace(manifests[path], binary=binary, invocation=invocation) for name, path in owners.items()}
    roots = tuple(dict.fromkeys(manifests[path].name for path in root_paths))
    limits = CompilerLimits().tighten(project_limits)

    for path in sorted(owners.values()):
        limits = limits.tighten(manifests[path].limits)

    externals = {(*name, external.name): external for name, path in owners.items() for external in manifests[path].external_types}
    analysis = analyze_sources(modules, roots, limits, externals)
    selected = tuple(sorted(owners)) if is_project else roots
    return analysis, owners_binary, selected


def load_manifest(path: Path, manifests: dict[Path, SourceManifest]) -> SourceManifest:
    if path not in manifests:
        if len(manifests) >= MAX_MANIFESTS:
            raise config_error(path, "CONFIG_LIMIT", "Configuration exceeds the source module limit")

        manifests[path] = read_module(read_config_yaml(path))

    return manifests[path]


def read_module(document: ConfigDocument) -> SourceManifest:
    path = document.path
    config = mapping(document, document.value, "module configuration", {"module", "sources", "excludes", "dependencies", "external_types", "targets", "compiler", "naming", "file_header", "formatting"})
    metadata = mapping(document, config.get("module", {}), "module", {"name", "version", "binary"})
    name = module_name(document, metadata)
    version = parse_version(document, metadata, "module")
    sources = strings(document, config.get("sources", ["idl/**/*.idl"]), "sources")
    excludes = strings(document, config.get("excludes", []), "excludes")
    dependencies = mapping(document, config.get("dependencies", {}), "dependencies")
    edges = []

    for alias, entry in dependencies.items():
        label = f"dependencies.{alias}"
        dependency = mapping(document, entry, label, {"path", "version"})
        relative_path = text(document, dependency.get("path"), f"{label}.path")
        dependency_version = parse_version(document, dependency, label)
        edges.append((manifest_path(path.parent / relative_path), dependency_version))

    targets = mapping(document, config.get("targets", {}), "targets", set(TARGET_KEYS))
    blocks = {target: mapping(document, entry, f"targets.{target}", TARGET_KEYS[target] | {"output", "templates", "formatting", "formatter"}) for target, entry in targets.items()}
    outputs = tuple((target, parse_output(document, block["output"], target)) for target, block in blocks.items() if "output" in block)
    c_prefix = setting(document, blocks, "c", "prefix", valid_c_prefix)
    cpp_namespace = setting(document, blocks, "cpp", "namespace", valid_cpp_namespace)
    objc_module = setting(document, blocks, "objc", "module", valid_clang_module)
    swift_module = setting(document, blocks, "swift", "module", valid_swift_module)
    objc_prefix = parse_objc_prefix(document, blocks.get("objc", {}))
    objc_swift_names = parse_swift_names(document, blocks.get("objc", {}))
    java_package = setting(document, blocks, "java", "package", valid_java_package)
    kotlin_package = setting(document, blocks, "kotlin", "package", valid_kotlin_package)
    kotlin_min_sdk = parse_min_sdk(document, blocks.get("kotlin", {}))
    kotlin_model_source = parse_model_source(document, blocks)
    dart_package = setting(document, blocks, "dart", "package", valid_dart_package)
    dart_integer_profile = setting(document, blocks, "dart", "integer_profile", DART_INTEGER_PROFILES.__contains__) or "portable"
    dart_web = parse_dart_web(document, blocks.get("dart", {}), dart_integer_profile)
    flutter_package = parse_flutter_package(document, blocks)
    wasm_module = setting(document, blocks, "wasm", "module", valid_esm_specifier)
    javascript_module = setting(document, blocks, "javascript", "module", valid_npm_package)
    typescript_module = setting(document, blocks, "typescript", "module", valid_npm_package)
    shares_declarations = parse_esm_packages(document, blocks, module_file_stem(tuple(name.split("."))))
    wasm_implementations = setting(document, blocks, "wasm", "implementations", valid_esm_specifier)
    dart_implementations = parse_dart_implementations(document, blocks.get("dart", {}))
    python_package = setting(document, blocks, "python", "package", valid_python_package)
    csharp_namespace = setting(document, blocks, "csharp", "namespace", valid_csharp_namespace)
    csharp_assembly = setting(document, blocks, "csharp", "assembly", valid_csharp_assembly)
    include_prefixes = {target: prefix for target in ("c", "cpp", "java", "kotlin", "wasm", "objc", "dart") if (prefix := setting(document, blocks, target, "include_prefix", valid_include_prefix)) is not None}
    templates = {target: parse_templates(document, block["templates"], target) for target, block in blocks.items() if "templates" in block}
    limits = parse_limits(document, config)
    check_file_names(document, blocks)
    module_naming = naming_rules(document, config, "naming")
    module_words = naming_acronyms(document, config, "naming", NAME_WORDS)
    target_naming = {target: merged_naming(module_naming, naming_rules(document, blocks.get(target, {}), f"targets.{target}.naming"), TARGET_DEFAULTS.get(target, CPP_DEFAULTS), naming_acronyms(document, blocks.get(target, {}), f"targets.{target}.naming", module_words)) for target in NAMED_TARGETS}
    # Every bundle carries the same C headers, so one setting names them everywhere, and no acronym list or target changes them.
    target_naming["c"] = merged_naming(module_naming, naming_rules(document, blocks.get("c", {}), "targets.c.naming", frozenset({FILES})), CPP_DEFAULTS, NAME_WORDS)
    target_naming["swift"] = replace(target_naming["swift"], labels=label_policy(document, blocks.get("swift", {})))
    external_types = parse_external_types(document, config.get("external_types", []), tuple(target for target in blocks if target not in PACKAGE_TARGETS))
    module_header = header_settings(document, config, "file_header")
    module_formatting = formatting_settings(document, config, "formatting")
    formatting = {target: Formatting(**(module_formatting | formatting_settings(document, blocks.get(target, {}), f"targets.{target}.formatting"))) for target in TARGET_KEYS}

    for target in targets:
        check_formatting(document, target, formatting[target])

    file_headers = {target: FileHeader(**(module_header | header_settings(document, blocks.get(target, {}), f"targets.{target}.file_header"))) for target in TARGET_KEYS}

    return SourceManifest(
        path,
        tuple(name.split(".")),
        version,
        sources,
        excludes,
        tuple(edges),
        tuple(blocks),
        outputs,
        c_prefix,
        cpp_namespace,
        objc_module,
        objc_prefix,
        kotlin_package,
        dart_package,
        limits,
        target_naming,
        include_prefixes,
        templates,
        tuple(dependencies),
        document,
        kotlin_min_sdk,
        swift_module,
        wasm_module=wasm_module,
        javascript_module=javascript_module,
        typescript_module=typescript_module,
        shares_declarations=shares_declarations,
        file_headers=file_headers,
        python_package=python_package,
        java_package=java_package,
        kotlin_model_source=kotlin_model_source,
        csharp_namespace=csharp_namespace,
        csharp_assembly=csharp_assembly,
        dart_integer_profile=dart_integer_profile,
        objc_swift_names=objc_swift_names,
        formatting=formatting,
        formatters={target: parse_formatter(document, block["formatter"], f"targets.{target}.formatter") for target, block in blocks.items() if "formatter" in block},
        dart_web=dart_web,
        wasm_implementations=wasm_implementations,
        dart_implementations=dart_implementations,
        flutter_package=flutter_package,
        declared_binary=parse_binary(document, metadata, "module.binary"),
        external_types=external_types,
    )


# Each descriptor is a file inside the module directory. A type name appears once per module, and the descriptor maps every target the module declares.
def parse_external_types(document: ConfigDocument, value: ConfigValue, targets: tuple[str, ...]) -> tuple[ExternalType, ...]:
    paths = strings(document, value, "external_types")
    folder = document.path.parent.resolve()
    owners: dict[str, str] = {}
    types = []

    for index, entry in enumerate(paths):
        label = f"external_types.{index}"
        path = template_path(document, entry, label)

        if not path.is_file():
            raise document.error("CONFIG_PATH", f"{label} must name a regular file", label)

        external = read_external_type(path, path.relative_to(folder).as_posix())

        if external.name in owners:
            raise external.document.error("EXTERNAL_TYPE_DUPLICATE", f"External type {external.name} is also described by {owners[external.name]}", "name")

        missing = [target for target in targets if target not in external.targets]

        if missing:
            raise external.document.error("EXTERNAL_TYPE_TARGET", f"External type {external.name} has no mapping for the declared target {missing[0]}. Add targets.{missing[0]} to {external.descriptor}.", "targets")

        owners[external.name] = external.descriptor
        types.append(external)

    return tuple(types)


def read_external_type(path: Path, descriptor: str) -> ExternalType:
    document = read_config_yaml(path)
    config = mapping(document, document.value, "external type", set(EXTERNAL_KEYS))
    missing = sorted(EXTERNAL_KEYS - config.keys())

    if missing:
        raise document.error("CONFIG_VALUE", f"The external type descriptor needs {', '.join(missing)}")

    schema = config["schema_version"]

    if schema != 1 or isinstance(schema, bool):
        raise document.error("CONFIG_VALUE", "schema_version must be 1", "schema_version")

    name = text(document, config["name"], "name")

    if not EXTERNAL_NAME.fullmatch(name):
        raise document.error("CONFIG_VALUE", "name must be a PascalCase identifier", "name")

    version = text(document, config["version"], "version")

    if not VERSION.fullmatch(version):
        raise document.error("CONFIG_VALUE", "version must use MAJOR.MINOR.PATCH", "version")

    representation = text(document, config["representation"], "representation")
    semantics = text(document, config["semantics"], "semantics")

    if semantics not in EXTERNAL_OWNERSHIP:
        raise document.error("CONFIG_VALUE", "semantics must be value or resource", "semantics")

    ownership = text(document, config["ownership"], "ownership")

    if ownership != EXTERNAL_OWNERSHIP[semantics]:
        raise document.error("CONFIG_VALUE", f"ownership of a {semantics} type must be {EXTERNAL_OWNERSHIP[semantics]}", "ownership")

    blocks = mapping(document, config["targets"], "targets", set(TARGET_KEYS))
    targets = {target: parse_external_target(document, target, block) for target, block in blocks.items()}
    return ExternalType(name, version, representation, semantics, ownership, targets, descriptor, document.digest, document)


# A target maps the type to a host type converted by a user adapter, or exposes the canonical representation as its public type.
def parse_external_target(document: ConfigDocument, target: str, value: ConfigValue) -> ExternalTarget:
    label = f"targets.{target}"
    references = "includes" if target in EXTERNAL_INCLUDE_TARGETS else "imports"
    block = mapping(document, value, label, {"type", references, "adapter", "expose_representation"})

    if "expose_representation" in block:
        if block["expose_representation"] is not True or len(block) != 1:
            raise document.error("CONFIG_VALUE", f"{label}.expose_representation must be true and the only key of {label}", f"{label}.expose_representation")

        return ExternalTarget(None, (), None)

    if "type" not in block or "adapter" not in block:
        raise document.error("CONFIG_VALUE", f"{label} needs type and adapter, or expose_representation: true", label)

    adapter_label = f"{label}.adapter"
    adapter = mapping(document, block["adapter"], adapter_label, {"type", references, "to_representation", "from_representation"})
    absent = sorted({"type", "to_representation", "from_representation"} - adapter.keys())

    if absent:
        raise document.error("CONFIG_VALUE", f"{adapter_label} needs {', '.join(absent)}", adapter_label)

    functions = [text(document, adapter[key], f"{adapter_label}.{key}") for key in ("to_representation", "from_representation")]
    invalid = [function for function in functions if not valid_identifier(function)]

    if invalid:
        raise document.error("CONFIG_VALUE", f"{adapter_label} names an adapter function that is not an identifier: {invalid[0]}", adapter_label)

    converter = ExternalAdapter(host_type(document, adapter["type"], f"{adapter_label}.type"), host_references(document, adapter.get(references, []), f"{adapter_label}.{references}"), functions[0], functions[1])
    return ExternalTarget(host_type(document, block["type"], f"{label}.type"), host_references(document, block.get(references, []), f"{label}.{references}"), converter)


def host_type(document: ConfigDocument, value: ConfigValue, label: str) -> str:
    name = text(document, value, label)

    if not HOST_TYPE.fullmatch(name):
        raise document.error("CONFIG_VALUE", f"{label} must be a type name of plain identifiers joined by :: or .", label)

    return name


# A header or import names code the consumer's build resolves, so it never climbs out of a folder or starts at the file system root.
def host_references(document: ConfigDocument, value: ConfigValue, label: str) -> tuple[str, ...]:
    references = strings(document, value, label)
    invalid = [reference for reference in references if not HOST_REFERENCE.fullmatch(reference) or ".." in reference.split("/")]

    if invalid:
        raise document.error("CONFIG_VALUE", f"{label} has a reference that is not a plain relative header or import: {invalid[0]}", label)

    return references


# The generated Dart package imports the library that defines the implementation classes the IDL names, so it depends on the app package that holds the library. The path names the library file inside the lib folder of that package, relative to the module YAML.
def parse_dart_implementations(document: ConfigDocument, block: dict[str, ConfigValue]) -> DartImplementations | None:
    label = "targets.dart.implementations"

    if "implementations" not in block:
        return None

    value = text(document, block["implementations"], label)
    library = real_path(document.path.parent / value)
    parts = library.parts
    folder = len(parts) - 1 - parts[::-1].index("lib") if "lib" in parts[:-1] else -1

    if not value.endswith(".dart") or folder < 1 or not library.is_file():
        raise document.error("CONFIG_VALUE", f"{label} must name an existing Dart library inside the lib folder of a package: {value}", label)

    root = Path(*parts[:folder])
    pubspec = root / "pubspec.yaml"

    try:
        name = DART_PUBSPEC_NAME.search(pubspec.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError) as error:
        raise document.error("CONFIG_VALUE", f"{label} must name a library of a package whose pubspec.yaml is readable UTF-8: {value}", label) from error

    if name is None or not valid_dart_package(name.group("name")):
        raise document.error("CONFIG_VALUE", f"{label} must name a library of a package whose pubspec.yaml has a name: {value}", label)

    return DartImplementations(name.group("name"), f"package:{name.group('name')}/{Path(*parts[folder + 1 :]).as_posix()}", root)


# The packages hold the JavaScript of the WebAssembly bundle, so the module declares both. JavaScript and TypeScript share the JavaScript package unless TypeScript has an implementation of its own, and a shared package has no other settings to read.
def parse_esm_packages(document: ConfigDocument, blocks: dict[str, dict[str, ConfigValue]], default: str) -> bool:
    declared = [target for target in ("javascript", "typescript") if target in blocks]

    if not declared:
        return False

    if "wasm" not in blocks:
        raise document.error("CONFIG_VALUE", f"targets.{declared[0]} needs targets.wasm, because the package calls the WebAssembly bindings of the module", f"targets.{declared[0]}")

    if "module" in blocks["wasm"]:
        raise document.error("CONFIG_VALUE", f"Other modules import the package, so name it in targets.{declared[0]}.module", "targets.wasm.module")

    source = setting(document, blocks, "typescript", "implementation_source", IMPLEMENTATION_SOURCES.__contains__)

    if source == "javascript" and "javascript" not in blocks:
        raise document.error("CONFIG_VALUE", "targets.typescript.implementation_source is javascript, but the module declares no javascript target", "targets.typescript.implementation_source")

    if len(declared) == 1:
        return False

    if source == "typescript":
        if blocks["javascript"].get("module", default) == blocks["typescript"].get("module", default):
            raise document.error("CONFIG_VALUE", "The JavaScript and TypeScript packages need different names. Set targets.typescript.module", "targets.typescript")

        return False

    unused = sorted(blocks["typescript"].keys() - {"implementation_source"})

    if unused:
        raise document.error("CONFIG_VALUE", f"The JavaScript package holds the TypeScript declarations, so set {unused[0]} in targets.javascript", f"targets.typescript.{unused[0]}")

    return True


# The Flutter plugin exports the Dart package of the module, so the module declares both.
def parse_flutter_package(document: ConfigDocument, blocks: dict[str, dict[str, ConfigValue]]) -> str | None:
    if "flutter" in blocks and "dart" not in blocks:
        raise document.error("CONFIG_VALUE", "targets.flutter needs targets.dart, because the plugin exports the Dart package of the module", "targets.flutter")

    return setting(document, blocks, "flutter", "package", valid_dart_package)


# Dart Web has no 64-bit int, so a package that also runs on the Web keeps the portable BigInt mapping.
def parse_dart_web(document: ConfigDocument, block: dict[str, ConfigValue], integer_profile: str) -> bool:
    web = block.get("web", False)

    if not isinstance(web, bool):
        raise document.error("CONFIG_TYPE", "targets.dart.web must be true or false", "targets.dart.web")

    if web and integer_profile != "portable":
        raise document.error("CONFIG_VALUE", "targets.dart.web needs targets.dart.integer_profile portable, because a Dart Web int cannot hold 64-bit values", "targets.dart.web")

    return web


def check_file_names(document: ConfigDocument, blocks: dict[str, dict[str, ConfigValue]]) -> None:
    for target, reason in FIXED_FILE_NAMES.items():
        label = f"targets.{target}.naming"

        if FILES in mapping(document, blocks.get(target, {}).get("naming", {}), label):
            raise document.error("CONFIG_VALUE", f"{label}.{FILES} cannot be set, because {reason}. Remove it, or set naming.{FILES} to name the C headers and native sources of the bundle", f"{label}.{FILES}")


def naming_rules(document: ConfigDocument, block: dict[str, ConfigValue], label: str, keys: frozenset[str] = NAMING_KEYS) -> dict[str, NamingRule]:
    categories = mapping(document, block.get("naming", {}), label, set(keys))
    rules = {}

    for category, value in categories.items():
        if category == "acronyms":
            continue

        key = f"{label}.{category}"
        settings = {"case": value} if isinstance(value, str) else mapping(document, value, key, {"case", "prefix", "suffix"})
        cases = FILE_CASES if category == FILES else CASES

        if "case" in settings and settings["case"] not in cases:
            raise document.error("CONFIG_VALUE", f"{key}.case must be one of {', '.join(cases)}", f"{key}.case")

        for affix in ("prefix", "suffix"):
            if affix in settings and (not isinstance(settings[affix], str) or not AFFIX.fullmatch(settings[affix])):
                raise document.error("CONFIG_VALUE", f"{key}.{affix} must contain only ASCII letters, digits and underscores, or be empty", f"{key}.{affix}")

        rules[category] = NamingRule(settings.get("case"), settings.get("prefix"), settings.get("suffix"))

    return rules


# The acronyms replace the inherited list, so an empty list splits names only at underscores, case changes and digits.
def naming_acronyms(document: ConfigDocument, block: dict[str, ConfigValue], label: str, inherited: NameWords) -> NameWords:
    naming = mapping(document, block.get("naming", {}), label, set(NAMING_KEYS))

    if "acronyms" not in naming:
        return inherited

    acronyms = naming["acronyms"]
    key = f"{label}.acronyms"

    if not isinstance(acronyms, list) or any(not isinstance(item, str) or ACRONYM.fullmatch(item) is None for item in acronyms):
        raise document.error("CONFIG_VALUE", f"{key} must be a list of words of 2 to 32 ASCII letters and digits that start with a letter", key)

    if len({item.lower() for item in acronyms}) != len(acronyms):
        raise document.error("CONFIG_VALUE", f"{key} must name each acronym once, whatever its case", key)

    return NameWords(tuple(acronyms))


# Header settings come from the module and from each target, which wins one key at a time.
# A formatter is an explicit command line, never a shell string. Generated file paths are appended to its arguments, and it runs with a timeout.
def parse_formatter(document: ConfigDocument, value: ConfigValue, label: str) -> ExternalFormatter:
    settings = mapping(document, value, label, {"command", "timeout"})
    command = settings.get("command")

    if not isinstance(command, list) or not command or any(not isinstance(part, str) or not part or "\x00" in part for part in command):
        raise document.error("CONFIG_VALUE", f"{label}.command must be a nonempty list of nonempty strings", f"{label}.command")

    timeout = settings.get("timeout", 60)

    if isinstance(timeout, bool) or not isinstance(timeout, int) or not 1 <= timeout <= 600:
        raise document.error("CONFIG_VALUE", f"{label}.timeout must be an integer number of seconds from 1 to 600", f"{label}.timeout")

    return ExternalFormatter(tuple(command), timeout, document.path.parent)


def formatting_settings(document: ConfigDocument, block: dict[str, ConfigValue], label: str) -> dict[str, int | str | bool]:
    settings = mapping(document, block.get("formatting", {}), label, set(FORMATTING_KEYS))
    parsed: dict[str, int | str | bool] = {}

    for key, value in settings.items():
        path = f"{label}.{key}"

        if key == "indent" and (isinstance(value, bool) or not isinstance(value, int) or not 1 <= value <= 8):
            raise document.error("CONFIG_VALUE", f"{path} must be an integer from 1 to 8", path)

        if key == "indent_style" and value not in INDENT_STYLES:
            raise document.error("CONFIG_VALUE", f"{path} must be spaces or tabs", path)

        if key == "line_endings" and value not in LINE_ENDINGS:
            raise document.error("CONFIG_VALUE", f"{path} must be lf or crlf", path)

        if key == "line_length" and (isinstance(value, bool) or not isinstance(value, int) or not 80 <= value <= 320):
            raise document.error("CONFIG_VALUE", f"{path} must be an integer from 80 to 320", path)

        if key == "max_blank_lines" and (isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 2):
            raise document.error("CONFIG_VALUE", f"{path} must be an integer from 0 to 2", path)

        if key == "brace_style" and value not in BRACE_STYLES:
            raise document.error("CONFIG_VALUE", f"{path} must be same_line or next_line", path)

        if key == "quotes" and value not in tuple(QUOTE_MARKS):
            raise document.error("CONFIG_VALUE", f"{path} must be single or double", path)

        if key in {"final_newline", "sort_imports"} and not isinstance(value, bool):
            raise document.error("CONFIG_TYPE", f"{path} must be true or false", path)

        parsed[key] = value

    return parsed


# An option that a target cannot honor fails instead of leaving the sources of that target as they are.
def check_formatting(document: ConfigDocument, target: str, formatting: Formatting) -> None:
    option = formatting.unsupported(target)

    if option is not None:
        honored = ", ".join(OPTION_TARGETS[option])
        raise document.error("CONFIG_VALUE", f"formatting.{option} cannot apply to the {target} target. Set it under targets.<target>.formatting of the targets that honor it: {honored}", f"targets.{target}.formatting.{option}")


def header_settings(document: ConfigDocument, block: dict[str, ConfigValue], label: str) -> dict[str, bool | str]:
    settings = mapping(document, block.get("file_header", {}), label, set(HEADER_KEYS))
    parsed: dict[str, bool | str] = {}

    for key, value in settings.items():
        path = f"{label}.{key}"

        if key in {"copyright", "license"}:
            if not isinstance(value, str) or len(value.strip().splitlines()) != 1:
                raise document.error("CONFIG_VALUE", f"{path} must be one nonempty line of text", path)

            parsed[key] = value.strip()
            continue

        if not isinstance(value, bool):
            raise document.error("CONFIG_TYPE", f"{path} must be true or false", path)

        parsed[key] = value

    return parsed


def label_policy(document: ConfigDocument, block: dict[str, ConfigValue]) -> str:
    labels = mapping(document, block.get("argument_labels", {}), "targets.swift.argument_labels", {"policy"})
    policy = labels.get("policy", "parameter_names")

    if policy not in LABEL_POLICIES:
        raise document.error("CONFIG_VALUE", f"targets.swift.argument_labels.policy must be one of {', '.join(LABEL_POLICIES)}", "targets.swift.argument_labels.policy")

    return policy


# A target's naming overrides the module's naming one property at a time, so a target can change only a prefix and keep the module's case.
def merged_naming(module: dict[str, NamingRule], target: dict[str, NamingRule], defaults: Mapping[str, NamingRule], words: NameWords) -> NamingPolicy:
    rules = {}

    for category in module.keys() | target.keys():
        base = module.get(category, NamingRule())
        override = target.get(category, NamingRule())
        rules[category] = NamingRule(override.case if override.case is not None else base.case, override.prefix if override.prefix is not None else base.prefix, override.suffix if override.suffix is not None else base.suffix)

    return NamingPolicy(rules, defaults=defaults, words=words)


# The JVM target that owns the records, enums, flags and variants. When Java is declared it owns them by default, so a Java and a Kotlin module share one model class each (section 9.5).
def parse_model_source(document: ConfigDocument, blocks: dict[str, dict[str, ConfigValue]]) -> str:
    source = setting(document, blocks, "kotlin", "model_source", MODEL_SOURCES.__contains__)

    if source == "java" and "java" not in blocks:
        raise document.error("CONFIG_VALUE", "targets.kotlin.model_source is java, but the module declares no java target", "targets.kotlin.model_source")

    if source is not None:
        return source

    return "java" if "java" in blocks and "kotlin" in blocks else "kotlin"


# The Android API level the generated Kotlin must run on, which decides whether java.time is available.
def parse_min_sdk(document: ConfigDocument, block: dict[str, ConfigValue]) -> int:
    if "min_sdk" not in block:
        return DEFAULT_MIN_SDK

    value = block["min_sdk"]

    # Booleans are integers in Python, so they are excluded explicitly.
    if type(value) is not int or value < MIN_SDK_FLOOR:
        raise document.error("CONFIG_VALUE", f"targets.kotlin.min_sdk must be an integer of at least {MIN_SDK_FLOOR}", "targets.kotlin.min_sdk")

    return value


def parse_limits(document: ConfigDocument, config: dict[str, ConfigValue]) -> dict[str, int]:
    compiler = mapping(document, config.get("compiler", {}), "compiler", {"limits"})
    limits = mapping(document, compiler.get("limits", {}), "compiler.limits", set(LIMIT_KEYS))
    settings = {}

    for key, value in limits.items():
        label = f"compiler.limits.{key}"

        # Booleans are integers in Python, so they are excluded explicitly.
        if type(value) is not int or value <= 0:
            raise document.error("CONFIG_TYPE", f"{label} must be a positive integer", label)

        settings[key] = value

    return settings


def setting(document: ConfigDocument, blocks: dict[str, dict[str, ConfigValue]], target: str, key: str, valid: Callable[[str], bool]) -> str | None:
    block = blocks.get(target, {})

    if key not in block:
        return None

    label = f"targets.{target}.{key}"
    value = text(document, block[key], label)

    if not valid(value):
        raise document.error("CONFIG_VALUE", f"Invalid {label}: {value}", label)

    return value


def parse_swift_names(document: ConfigDocument, block: dict[str, ConfigValue]) -> ObjcSwiftNames:
    label = "targets.objc.swift_names"
    flags = mapping(document, block.get("swift_names", {}), label, {"enabled", "remove_prefix", "remove_suffix"})

    for key, value in flags.items():
        if not isinstance(value, bool):
            raise document.error("CONFIG_TYPE", f"{label}.{key} must be true or false", f"{label}.{key}")

    return ObjcSwiftNames(**flags)


def parse_objc_prefix(document: ConfigDocument, block: dict[str, ConfigValue]) -> str | None:
    if "prefix" not in block:
        return None

    prefix = block["prefix"]

    if not isinstance(prefix, str) or not OBJC_PREFIX.fullmatch(prefix) or "__" in prefix:
        raise document.error("CONFIG_VALUE", "targets.objc.prefix must be an Objective-C identifier prefix or an empty string", "targets.objc.prefix")

    return prefix


def parse_output(document: ConfigDocument, value: ConfigValue, target: str) -> str:
    label = f"targets.{target}.output"
    output = text(document, value, label)
    parts = output.split("/")

    if any(not OUTPUT_COMPONENT.fullmatch(part) or part in {".", ".."} for part in parts):
        raise document.error("CONFIG_PATH", f"{label} must be a relative path of plain directory names inside the module directory", label)

    return output


def parse_templates(document: ConfigDocument, value: ConfigValue, target: str) -> TemplateSettings:
    label = f"targets.{target}.templates"
    block = mapping(document, value, label, {"directory", "overrides", "inherit_builtin"})
    root = document.path.parent
    directory = template_path(document, block["directory"], f"{label}.directory") if "directory" in block else None

    if directory is not None and not directory.is_dir():
        raise document.error("CONFIG_PATH", f"{label}.directory must be a directory", f"{label}.directory")

    inherit_builtin = block.get("inherit_builtin", True)

    if not isinstance(inherit_builtin, bool):
        raise document.error("CONFIG_TYPE", f"{label}.inherit_builtin must be true or false", f"{label}.inherit_builtin")

    overrides = {}
    known = builtin_template_ids()

    for template, file in mapping(document, block.get("overrides", {}), f"{label}.overrides").items():
        key = f"{label}.overrides.{template}"

        if template not in known:
            raise document.error("CONFIG_VALUE", f"{label}.overrides names an unknown template ID: {template}", key)

        overrides[template] = template_path(document, file, key)

        if not overrides[template].is_file():
            raise document.error("CONFIG_PATH", f"{key} must name a regular file", key)

    return TemplateSettings(root, directory, overrides, inherit_builtin)


# A template path is relative to the module file and resolves inside the module directory, so neither a parent component nor a symlink can reach elsewhere.
def template_path(document: ConfigDocument, value: ConfigValue, label: str) -> Path:
    relative = Path(text(document, value, label))
    folder = document.path.parent

    if relative.is_absolute() or ".." in relative.parts:
        raise document.error("CONFIG_PATH", f"{label} must be a relative path inside the module directory", label)

    try:
        resolved = (folder / relative).resolve(strict=True)
    except (OSError, RuntimeError) as error:
        raise document.error("CONFIG_PATH", f"{label} does not exist", label) from error

    if not resolved.is_relative_to(folder.resolve()):
        raise document.error("CONFIG_PATH", f"{label} must resolve inside the module directory", label)

    return resolved


def valid_c_prefix(prefix: str) -> bool:
    return C_PREFIX.fullmatch(prefix) is not None and not reserved_c_prefix(prefix)


def valid_include_prefix(prefix: str) -> bool:
    return INCLUDE_PREFIX.fullmatch(prefix) is not None


# An ESM specifier is a package name or a relative path that importing modules write in their import statements, never an absolute machine path.
def valid_esm_specifier(specifier: str) -> bool:
    return re.fullmatch(r"(?:@[a-z0-9][a-z0-9._-]*/)?[A-Za-z0-9._-]+(?:/[A-Za-z0-9._-]+)*", specifier) is not None or re.fullmatch(r"\.{1,2}(?:/[A-Za-z0-9._-]+)+", specifier) is not None


def valid_npm_package(package: str) -> bool:
    return len(package) <= 214 and NPM_PACKAGE.fullmatch(package) is not None


def valid_csharp_namespace(namespace: str) -> bool:
    return CSHARP_NAMESPACE.fullmatch(namespace) is not None


def valid_csharp_assembly(assembly: str) -> bool:
    return CSHARP_ASSEMBLY.fullmatch(assembly) is not None


# The app binary is a file stem on every platform and a C identifier, because Python names its module init function after it.
def parse_binary(document: ConfigDocument, metadata: dict[str, ConfigValue], label: str) -> str | None:
    if "binary" not in metadata:
        return None

    binary = text(document, metadata["binary"], label)

    if BINARY_NAME.fullmatch(binary) is None:
        raise document.error("CONFIG_VALUE", f"Invalid app binary name: {binary}. Use snake_case such as shop_app.", label)

    return binary


# Without a declared name the binary is named after the project, or after the first selected module, with a native suffix. The suffix keeps it apart from the names of the generated API, such as a Python package or a .NET assembly that loaders find by the same name.
def default_binary(document: ConfigDocument, project_name: str | None, module: tuple[str, ...]) -> str:
    source = project_name if project_name is not None else ".".join(module)
    binary = "_".join([*NAME_WORDS.split(source), "native"])

    if BINARY_NAME.fullmatch(binary) is None:
        raise document.error("CONFIG_VALUE", f"Cannot derive an app binary name from {source!r}. Set project.binary.", "project.name")

    return binary


# A Python package is one importable snake_case name that is not a keyword.
def valid_python_package(package: str) -> bool:
    return PYTHON_PACKAGE.fullmatch(package) is not None and not keyword.iskeyword(package)


def module_name(document: ConfigDocument, metadata: dict[str, ConfigValue]) -> str:
    folder = document.path.parent

    if "name" in metadata:
        name = text(document, metadata["name"], "module.name")

        if not valid_module_name(name):
            raise document.error("CONFIG_VALUE", f"Invalid module name: {name}", "module.name")

        return name

    name = folder.name.replace("-", "_")

    if not valid_module_name(name):
        raise document.error("CONFIG_VALUE", f"Cannot derive a module name from the directory {folder.name!r}. Set module.name.", "module")

    return name


def valid_module_name(name: str) -> bool:
    return all(valid_identifier(part) for part in name.split("."))


def manifest_path(path: Path) -> Path:
    try:
        resolved = path.resolve(strict=True)
    except (OSError, RuntimeError) as error:
        raise config_error(path, "CONFIG_READ", "Cannot resolve the configuration file") from error

    if not resolved.is_file():
        raise config_error(path, "CONFIG_READ", "Configuration must be a regular file")

    return resolved


def mapping(document: ConfigDocument, value: ConfigValue | None, label: str, keys: set[str] | None = None) -> dict[str, ConfigValue]:
    if not isinstance(value, dict):
        raise document.error("CONFIG_TYPE", f"{label} must be a mapping", label)

    if keys is not None:
        unknown = sorted(value.keys() - keys)

        if unknown:
            first = f"{label}.{unknown[0]}" if label in document.locations else unknown[0]
            raise document.error("CONFIG_UNKNOWN_KEY", f"Unknown or unsupported {label} keys: {', '.join(unknown)}", first)

    return value


def text(document: ConfigDocument, value: ConfigValue | None, label: str, key: str | None = None) -> str:
    if not isinstance(value, str) or not value or "\x00" in value:
        raise document.error("CONFIG_TYPE", f"{label} must be a nonempty string", key or label)

    return value


def strings(document: ConfigDocument, value: ConfigValue, label: str) -> tuple[str, ...]:
    if not isinstance(value, list):
        raise document.error("CONFIG_TYPE", f"{label} must be a list", label)

    return tuple(text(document, item, label, f"{label}.{index}") for index, item in enumerate(value))


def parse_version(document: ConfigDocument, metadata: dict[str, ConfigValue], scope: str) -> str | None:
    if "version" not in metadata:
        return None

    label = f"{scope}.version"
    version = text(document, metadata["version"], label)

    if not VERSION.fullmatch(version):
        raise document.error("CONFIG_VALUE", "Version must use MAJOR.MINOR.PATCH", label)

    return version
