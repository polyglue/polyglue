import re

from polyglue.compiler_limits import DEFAULT_LIMITS, LIMIT_KEYS
from polyglue.config_document import ConfigValue
from polyglue.config_setting import ConfigSetting
from polyglue.name_words import DEFAULT_ACRONYMS
from polyglue.naming_policy import CASES, CATEGORIES, FILE_CASES, LABEL_POLICIES

SCHEMA_FORMAT = 1
TARGETS = ("c", "cpp", "swift", "objc", "java", "kotlin", "dart", "flutter", "wasm", "javascript", "typescript", "python", "csharp")
NAMED_TARGETS = ("cpp", "swift", "objc", "java", "kotlin", "dart", "wasm", "python", "csharp")
# The targets that name their own files. Java and Python take a name from the file, and the packages of Flutter, JavaScript and TypeScript use the files of another target.
FILE_TARGETS = ("c", "cpp", "swift", "objc", "kotlin", "dart", "wasm", "csharp")
PLACEHOLDERS = {"<target>": "|".join(TARGETS), "<files>": "|".join(FILE_TARGETS), "<named>": "|".join(NAMED_TARGETS), "<alias>": "[^.]+", "<category>": "|".join(CATEGORIES), "<template>": ".+", "<header>": "generated_warning|copyright|license|include_generator_version|include_source_path"}

# The schema is the single list of accepted keys. Validation, the documentation check and the effective settings report all read it.
SETTINGS = (
    ConfigSetting("project.name", "project", "string", "nonempty string", None, "None", "replace"),
    ConfigSetting("project.version", "project", "string", "MAJOR.MINOR.PATCH", None, "No version", "replace"),
    ConfigSetting("project.binary", "project", "string", "snake_case file stem", None, "The project name in snake_case with `_native` added, or the first listed module name in snake_case with `_native` added when the project has no name", "replace"),
    ConfigSetting("modules", "project", "list<string>", "paths of module YAML files, at least one", None, "None, required in a project", "replace"),
    ConfigSetting("module.name", "module", "string", "dotted IDL identifiers", None, "The folder name of `module.yaml`, with `-` replaced by `_`", "replace"),
    ConfigSetting("module.version", "module", "string", "MAJOR.MINOR.PATCH", None, "No version", "replace"),
    ConfigSetting("module.binary", "module", "string", "snake_case file stem, only in the module YAML that is generated", None, "The module name in snake_case with `_native` added", "replace"),
    ConfigSetting("sources", "module", "list<string>", "paths or glob patterns relative to the module YAML", ["idl/**/*.idl"], "`[idl/**/*.idl]`", "replace"),
    ConfigSetting("excludes", "module", "list<string>", "paths or glob patterns relative to the module YAML", [], "`[]`", "replace"),
    ConfigSetting("dependencies.<alias>.path", "module", "string", "path of a module YAML file", None, "None", "replace"),
    ConfigSetting("dependencies.<alias>.version", "module", "string", "MAJOR.MINOR.PATCH", None, "Any version", "replace"),
    ConfigSetting("external_types", "module", "list<string>", "paths of external type descriptors inside the module directory", [], "`[]`", "replace"),
    ConfigSetting("targets.<target>", "target", "mapping", ", ".join(TARGETS), None, "Not generated", "merge"),
    ConfigSetting("targets.<target>.output", "target", "string", "relative path of plain directory names inside the module directory", None, "`generated/<target>`", "replace"),
    ConfigSetting("targets.c.prefix", "target", "string", "lowercase snake_case C identifier that is not polyglue and does not start with polyglue_", None, "The module name in snake_case, with `.` replaced by `_`", "replace"),
    ConfigSetting("targets.c.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", "replace"),
    ConfigSetting("targets.cpp.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", "replace"),
    ConfigSetting("targets.java.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", "replace"),
    ConfigSetting("targets.kotlin.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", "replace"),
    ConfigSetting("targets.objc.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", "replace"),
    ConfigSetting("targets.wasm.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", "replace"),
    ConfigSetting("targets.dart.include_prefix", "target", "string", "lowercase path of up to eight segments", None, "None", "replace"),
    ConfigSetting("targets.wasm.module", "target", "string", "ESM package name or relative path", None, "The module name in kebab-case", "replace"),
    ConfigSetting("targets.javascript.module", "target", "string", "npm package name", None, "The module name in kebab-case", "replace"),
    ConfigSetting("targets.typescript.module", "target", "string", "npm package name, only in a package of its own", None, "The module name in kebab-case", "replace"),
    ConfigSetting("targets.typescript.implementation_source", "target", "string", "`javascript` or `typescript`", None, "`javascript` when the module also declares JavaScript, otherwise `typescript`", "replace"),
    ConfigSetting("targets.cpp.namespace", "target", "string", "C++ namespace of identifiers, no reserved names", None, "The module name, with `.` replaced by `::`", "replace"),
    ConfigSetting("naming.acronyms", "module", "list<string>", "words of 2 to 32 ASCII letters and digits", list(DEFAULT_ACRONYMS), "See [Naming](#-naming)", "replace"),
    ConfigSetting("targets.<named>.naming.acronyms", "target", "list<string>", "words of 2 to 32 ASCII letters and digits", None, "The module `naming.acronyms`, see [Naming](#-naming)", "replace"),
    ConfigSetting("naming.<category>", "module", "string or mapping", f"a case ({', '.join(CASES)}) or a mapping of case, prefix and suffix", None, "See [Naming](#-naming)", "inherit"),
    ConfigSetting("targets.<named>.naming.<category>", "target", "string or mapping", f"a case ({', '.join(CASES)}) or a mapping of case, prefix and suffix", None, "The module `naming`, see [Naming](#-naming)", "inherit"),
    ConfigSetting("naming.files", "module", "string or mapping", f"a case ({', '.join(FILE_CASES)}) or a mapping of case, prefix and suffix", None, "See [File Names](#-file-names)", "inherit"),
    ConfigSetting("targets.<files>.naming.files", "target", "string or mapping", f"a case ({', '.join(FILE_CASES)}) or a mapping of case, prefix and suffix", None, "The module `naming.files`, see [File Names](#-file-names)", "inherit"),
    ConfigSetting("formatting.indent", "module", "integer", "1 to 8", None, "The template's own step: four spaces, two for Dart", "replace"),
    ConfigSetting("formatting.indent_style", "module", "string", "`spaces` or `tabs`", "spaces", "`spaces`", "replace"),
    ConfigSetting("formatting.line_endings", "module", "string", "`lf` or `crlf`", "lf", "`lf`", "replace"),
    ConfigSetting("formatting.final_newline", "module", "boolean", "true or false", True, "`true`", "replace"),
    ConfigSetting("formatting.line_length", "module", "integer", "80 to 320", None, "No limit", "replace"),
    ConfigSetting("formatting.max_blank_lines", "module", "integer", "0 to 2", None, "The template's own blank lines", "replace"),
    ConfigSetting("formatting.brace_style", "module", "string", "`same_line` or `next_line`", None, "The template's own style: the next line in C#, the same line elsewhere", "replace"),
    ConfigSetting("formatting.quotes", "module", "string", "`single` or `double`", None, "The template's own quotes", "replace"),
    ConfigSetting("formatting.sort_imports", "module", "boolean", "true or false", False, "`false`", "replace"),
    ConfigSetting("targets.<target>.formatter", "target", "mapping", "command and timeout", None, "No formatter", "replace"),
    ConfigSetting("targets.<target>.formatter.command", "target", "list of strings", "the executable, then its arguments", None, "None", "replace"),
    ConfigSetting("targets.<target>.formatter.timeout", "target", "integer", "1 to 600 seconds", 60, "`60`", "replace"),
    ConfigSetting("targets.<target>.formatting", "target", "mapping", "the `formatting` keys", None, "The module `formatting`", "merge"),
    ConfigSetting("file_header.generated_warning", "module", "boolean", "true or false", True, "`true`", "replace"),
    ConfigSetting("file_header.copyright", "module", "string", "one line of text", None, "None", "replace"),
    ConfigSetting("file_header.license", "module", "string", "one line of text, such as an SPDX identifier", None, "None", "replace"),
    ConfigSetting("file_header.include_generator_version", "module", "boolean", "true or false", False, "`false`", "replace"),
    ConfigSetting("file_header.include_source_path", "module", "boolean", "true or false", False, "`false`", "replace"),
    ConfigSetting("targets.<target>.file_header", "target", "mapping", "the `file_header` keys", None, "The module `file_header`", "merge"),
    ConfigSetting("targets.<target>.file_header.<header>", "target", "boolean or string", "a `file_header` key", None, "The module `file_header` key", "replace"),
    ConfigSetting("targets.swift.argument_labels", "target", "mapping", "policy", None, "None", "merge"),
    ConfigSetting("targets.swift.argument_labels.policy", "target", "string", ", ".join(LABEL_POLICIES), "parameter_names", "`parameter_names`", "replace"),
    ConfigSetting("targets.objc.module", "target", "string", "Clang module name", None, "The module name in PascalCase", "replace"),
    ConfigSetting("targets.swift.module", "target", "string", "Swift module name that is not a keyword or Swift", None, "The module name in PascalCase", "replace"),
    ConfigSetting("targets.objc.prefix", "target", "string", "Objective-C identifier prefix or empty", None, "The module name in PascalCase", "replace"),
    ConfigSetting("targets.java.package", "target", "string", "dotted Java identifiers without keywords, not starting with java or kotlin", None, "The module name in snake_case", "replace"),
    ConfigSetting("targets.kotlin.package", "target", "string", "dotted Java identifiers, not starting with java or kotlin", None, "The module name in snake_case, or the Java package plus `.kotlin` when the module also declares Java", "replace"),
    ConfigSetting("targets.kotlin.model_source", "target", "string", "`java` or `kotlin`", None, "`java` when the module also declares Java, otherwise `kotlin`", "replace"),
    ConfigSetting("targets.kotlin.min_sdk", "target", "integer", "Android API level of at least 21", 26, "`26`", "replace"),
    ConfigSetting("targets.dart.package", "target", "string", "lowercase Dart package name that is not a reserved word", None, "The module name in snake_case, with `.` replaced by `_`", "replace"),
    ConfigSetting("targets.flutter.package", "target", "string", "lowercase Dart package name that differs from the Dart package", None, "The Dart package name plus `_flutter`", "replace"),
    ConfigSetting("targets.objc.swift_names", "target", "mapping", "enabled, remove_prefix and remove_suffix", None, "All `true`", "merge"),
    ConfigSetting("targets.objc.swift_names.enabled", "target", "boolean", "true or false", True, "`true`", "replace"),
    ConfigSetting("targets.objc.swift_names.remove_prefix", "target", "boolean", "true or false", True, "`true`", "replace"),
    ConfigSetting("targets.objc.swift_names.remove_suffix", "target", "boolean", "true or false", True, "`true`", "replace"),
    ConfigSetting("targets.dart.integer_profile", "target", "string", "`portable` or `native`", "portable", "`portable`", "replace"),
    ConfigSetting("targets.dart.web", "target", "boolean", "true or false", False, "`false`", "replace"),
    ConfigSetting("targets.dart.implementations", "target", "string", "path of a Dart library inside the lib folder of a package, relative to the module YAML", None, "None", "replace"),
    ConfigSetting("targets.wasm.implementations", "target", "string", "ESM package name or relative path, resolved from the generated JavaScript", None, "None", "replace"),
    ConfigSetting("targets.csharp.assembly", "target", "string", "dotted .NET assembly name that differs from the app binary", None, "The name of your C# project", "replace"),
    ConfigSetting("targets.csharp.namespace", "target", "string", "dotted PascalCase C# namespace", None, "The module name in PascalCase", "replace"),
    ConfigSetting("targets.python.package", "target", "string", "snake_case Python package name that is not a keyword", None, "The module name in snake_case", "replace"),
    ConfigSetting("targets.<target>.templates.directory", "target", "string", "folder inside the module directory", None, "None", "replace"),
    ConfigSetting("targets.<target>.templates.overrides.<template>", "target", "string", "file inside the module directory, keyed by a built-in template ID", None, "None", "replace"),
    ConfigSetting("targets.<target>.templates.inherit_builtin", "target", "boolean", "true or false", True, "`true`", "replace"),
    *(ConfigSetting(f"compiler.limits.{key}", "project or module", "integer", "positive integer, may only lower the limit", getattr(DEFAULT_LIMITS, key), str(getattr(DEFAULT_LIMITS, key)), "smallest") for key in sorted(LIMIT_KEYS)),
)


def schema_document() -> dict[str, ConfigValue]:
    return {"format": SCHEMA_FORMAT, "settings": [setting.document() for setting in SETTINGS]}


def setting_for(key: str) -> ConfigSetting | None:
    return next((setting for setting in SETTINGS if setting_pattern(setting).fullmatch(key)), None)


def setting_pattern(setting: ConfigSetting) -> re.Pattern[str]:
    parts = re.split(r"(<[a-z]+>)", setting.path)
    return re.compile("".join(f"(?:{PLACEHOLDERS[part]})" if part in PLACEHOLDERS else re.escape(part) for part in parts))
