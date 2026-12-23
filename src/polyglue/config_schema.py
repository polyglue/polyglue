import re

from polyglue.compiler_limits import DEFAULT_LIMITS, LIMIT_KEYS
from polyglue.config_document import ConfigValue
from polyglue.config_setting import ConfigSetting
from polyglue.naming_policy import CASES, CATEGORIES, LABEL_POLICIES

SCHEMA_FORMAT = 1
TARGETS = ("c", "cpp", "swift", "objc", "java", "kotlin", "dart", "flutter", "wasm", "javascript", "typescript", "python", "csharp")
NAMED_TARGETS = ("cpp", "swift", "objc", "java", "kotlin", "dart", "wasm", "python", "csharp")
PLACEHOLDERS = {"<target>": "|".join(TARGETS), "<named>": "|".join(NAMED_TARGETS), "<alias>": "[^.]+", "<category>": "|".join(CATEGORIES), "<template>": ".+", "<header>": "generated_warning|copyright|license|include_generator_version|include_source_path"}

# The schema is the single list of accepted keys. Validation, the documentation check and the effective settings report all read it.
SETTINGS = (
    ConfigSetting("project.name", "project", "string", "nonempty string", None, "None", True, "replace"),
    ConfigSetting("project.version", "project", "string", "MAJOR.MINOR.PATCH", None, "No version", True, "replace"),
    ConfigSetting("project.binary", "project", "string", "snake_case file stem", None, "The project name in snake_case with `_native` added, or the first listed module name in snake_case with `_native` added when the project has no name", False, "replace"),
    ConfigSetting("modules", "project", "list<string>", "paths of module YAML files, at least one", None, "None, required in a project", False, "replace"),
    ConfigSetting("module.name", "module", "string", "dotted IDL identifiers", None, "The folder name of `module.yaml`, with `-` replaced by `_`", False, "replace"),
    ConfigSetting("module.version", "module", "string", "MAJOR.MINOR.PATCH", None, "No version", True, "replace"),
    ConfigSetting("module.binary", "module", "string", "snake_case file stem, only in the module YAML that is generated", None, "The module name in snake_case with `_native` added", False, "replace"),
    ConfigSetting("sources", "module", "list<string>", "paths or glob patterns relative to the module YAML", ["idl/**/*.idl"], "`[idl/**/*.idl]`", False, "replace"),
    ConfigSetting("excludes", "module", "list<string>", "paths or glob patterns relative to the module YAML", [], "`[]`", False, "replace"),
    ConfigSetting("dependencies.<alias>.path", "module", "string", "path of a module YAML file", None, "None", False, "replace"),
    ConfigSetting("dependencies.<alias>.version", "module", "string", "MAJOR.MINOR.PATCH", None, "Any version", True, "replace"),
    ConfigSetting("external_types", "module", "list<string>", "paths of external type descriptors inside the module directory", [], "`[]`", False, "replace"),
    ConfigSetting("targets.<target>", "target", "mapping", ", ".join(TARGETS), None, "Not generated", False, "merge"),
    ConfigSetting("targets.<target>.output", "target", "string", "relative path of plain directory names inside the module directory", None, "`generated/<target>`", False, "replace"),
    ConfigSetting("targets.c.prefix", "target", "string", "lowercase snake_case C identifier that is not polyglue and does not start with polyglue_", None, "The module name in snake_case, with `.` replaced by `_`", False, "replace"),
    ConfigSetting("targets.c.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", True, "replace"),
    ConfigSetting("targets.cpp.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", True, "replace"),
    ConfigSetting("targets.java.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", True, "replace"),
    ConfigSetting("targets.kotlin.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", True, "replace"),
    ConfigSetting("targets.objc.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", True, "replace"),
    ConfigSetting("targets.wasm.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", True, "replace"),
    ConfigSetting("targets.dart.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", True, "replace"),
    ConfigSetting("targets.wasm.module", "target", "string", "ESM package name or relative path", None, "The module name in kebab-case", False, "replace"),
    ConfigSetting("targets.javascript.module", "target", "string", "npm package name", None, "The module name in kebab-case", False, "replace"),
    ConfigSetting("targets.typescript.module", "target", "string", "npm package name, only in a package of its own", None, "The module name in kebab-case", False, "replace"),
    ConfigSetting("targets.typescript.implementation_source", "target", "string", "`javascript` or `typescript`", None, "`javascript` when the module also declares JavaScript, otherwise `typescript`", False, "replace"),
    ConfigSetting("targets.cpp.namespace", "target", "string", "C++ namespace of identifiers, no reserved names", None, "The module name, with `.` replaced by `::`", False, "replace"),
    ConfigSetting("naming.<category>", "module", "string or mapping", f"a case ({', '.join(CASES)}) or a mapping of case, prefix and suffix", None, "See [Naming](#-naming)", False, "inherit"),
    ConfigSetting("targets.<named>.naming.<category>", "target", "string or mapping", f"a case ({', '.join(CASES)}) or a mapping of case, prefix and suffix", None, "The module `naming`, see [Naming](#-naming)", False, "inherit"),
    ConfigSetting("formatting.indent", "module", "integer", "1 to 8", None, "The template's own step: four spaces, two for Dart", True, "replace"),
    ConfigSetting("formatting.indent_style", "module", "string", "`spaces` or `tabs`", "spaces", "`spaces`", False, "replace"),
    ConfigSetting("formatting.line_endings", "module", "string", "`lf` or `crlf`", "lf", "`lf`", False, "replace"),
    ConfigSetting("formatting.final_newline", "module", "boolean", "true or false", True, "`true`", False, "replace"),
    ConfigSetting("targets.<target>.formatter", "target", "mapping", "command and timeout", None, "No formatter", True, "replace"),
    ConfigSetting("targets.<target>.formatter.command", "target", "list of strings", "the executable, then its arguments", None, "None", False, "replace"),
    ConfigSetting("targets.<target>.formatter.timeout", "target", "integer", "1 to 600 seconds", 60, "`60`", False, "replace"),
    ConfigSetting("targets.<target>.formatting", "target", "mapping", "the `formatting` keys", None, "The module `formatting`", False, "merge"),
    ConfigSetting("file_header.generated_warning", "module", "boolean", "true or false", True, "`true`", False, "replace"),
    ConfigSetting("file_header.copyright", "module", "string", "one line of text", None, "None", True, "replace"),
    ConfigSetting("file_header.license", "module", "string", "one line of text, such as an SPDX identifier", None, "None", True, "replace"),
    ConfigSetting("file_header.include_generator_version", "module", "boolean", "true or false", False, "`false`", False, "replace"),
    ConfigSetting("file_header.include_source_path", "module", "boolean", "true or false", False, "`false`", False, "replace"),
    ConfigSetting("targets.<target>.file_header", "target", "mapping", "the `file_header` keys", None, "The module `file_header`", False, "merge"),
    ConfigSetting("targets.<target>.file_header.<header>", "target", "boolean or string", "a `file_header` key", None, "The module `file_header` key", True, "replace"),
    ConfigSetting("targets.swift.argument_labels", "target", "mapping", "policy", None, "None", False, "merge"),
    ConfigSetting("targets.swift.argument_labels.policy", "target", "string", ", ".join(LABEL_POLICIES), "parameter_names", "`parameter_names`", False, "replace"),
    ConfigSetting("targets.objc.module", "target", "string", "Clang module name", None, "The module name in PascalCase", False, "replace"),
    ConfigSetting("targets.swift.module", "target", "string", "Swift module name", None, "The module name in PascalCase", False, "replace"),
    ConfigSetting("targets.objc.prefix", "target", "string", "Objective-C identifier prefix or empty", None, "The module name in PascalCase", False, "replace"),
    ConfigSetting("targets.java.package", "target", "string", "dotted Java identifiers, not starting with java or kotlin", None, "The module name in snake_case", False, "replace"),
    ConfigSetting("targets.kotlin.package", "target", "string", "dotted Java identifiers, not starting with java or kotlin", None, "The module name in snake_case, or the Java package plus `.kotlin` when the module also declares Java", False, "replace"),
    ConfigSetting("targets.kotlin.model_source", "target", "string", "`java` or `kotlin`", None, "`java` when the module also declares Java, otherwise `kotlin`", False, "replace"),
    ConfigSetting("targets.kotlin.min_sdk", "target", "integer", "Android API level of at least 21", 26, "`26`", False, "replace"),
    ConfigSetting("targets.dart.package", "target", "string", "lowercase Dart package name", None, "The module name in snake_case, with `.` replaced by `_`", False, "replace"),
    ConfigSetting("targets.flutter.package", "target", "string", "lowercase Dart package name that differs from the Dart package", None, "The Dart package name plus `_flutter`", False, "replace"),
    ConfigSetting("targets.objc.swift_names", "target", "mapping", "enabled, remove_prefix and remove_suffix", None, "All `true`", False, "merge"),
    ConfigSetting("targets.objc.swift_names.enabled", "target", "boolean", "true or false", True, "`true`", False, "replace"),
    ConfigSetting("targets.objc.swift_names.remove_prefix", "target", "boolean", "true or false", True, "`true`", False, "replace"),
    ConfigSetting("targets.objc.swift_names.remove_suffix", "target", "boolean", "true or false", True, "`true`", False, "replace"),
    ConfigSetting("targets.dart.integer_profile", "target", "string", "`portable` or `native`", "portable", "`portable`", False, "replace"),
    ConfigSetting("targets.dart.web", "target", "boolean", "true or false", False, "`false`", False, "replace"),
    ConfigSetting("targets.dart.implementations", "target", "string", "path of a Dart library inside the lib folder of a package, relative to the module YAML", None, "None", False, "replace"),
    ConfigSetting("targets.wasm.implementations", "target", "string", "ESM package name or relative path, resolved from the generated JavaScript", None, "None", False, "replace"),
    ConfigSetting("targets.csharp.namespace", "target", "string", "dotted PascalCase C# namespace", None, "The module name in PascalCase", False, "replace"),
    ConfigSetting("targets.python.package", "target", "string", "snake_case Python package name that is not a keyword", None, "The module name in snake_case", False, "replace"),
    ConfigSetting("targets.<target>.templates.directory", "target", "string", "folder inside the module directory", None, "None", True, "replace"),
    ConfigSetting("targets.<target>.templates.overrides.<template>", "target", "string", "file inside the module directory, keyed by a built-in template ID", None, "None", True, "replace"),
    ConfigSetting("targets.<target>.templates.inherit_builtin", "target", "boolean", "true or false", True, "`true`", False, "replace"),
    *(ConfigSetting(f"compiler.limits.{key}", "project or module", "integer", "positive integer, may only lower the limit", getattr(DEFAULT_LIMITS, key), str(getattr(DEFAULT_LIMITS, key)), False, "smallest") for key in sorted(LIMIT_KEYS)),
)


def schema_document() -> dict[str, ConfigValue]:
    return {"format": SCHEMA_FORMAT, "settings": [setting.document() for setting in SETTINGS]}


def setting_for(key: str) -> ConfigSetting | None:
    return next((setting for setting in SETTINGS if setting_pattern(setting).fullmatch(key)), None)


def setting_pattern(setting: ConfigSetting) -> re.Pattern[str]:
    parts = re.split(r"(<[a-z]+>)", setting.path)
    return re.compile("".join(f"(?:{PLACEHOLDERS[part]})" if part in PLACEHOLDERS else re.escape(part) for part in parts))
