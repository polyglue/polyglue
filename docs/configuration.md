# Configuration

PolyGlue reads one `module.yaml` beside your IDL files. Every key is optional. Anything you leave out uses the default shown below. The command line only chooses the manifest, the target and, optionally, the output directory.

## Quick start

From the repository, set up the locked environment and check the entry point.

~~~bash
make sync
uv run --locked polyglue --version
~~~

Create a folder named `account` with this `account.idl`. IDL files have no module line, because the manifest owns the module identity.

~~~idl
record Account {
    id: uint64;
}

interface Accounts {
    load(id: uint64): Account;
}
~~~

Add a `module.yaml` next to it that selects the file and declares two targets.

~~~yaml
sources: [account.idl]
targets:
  cpp: {}
  kotlin:
    package: com.example.account
~~~

Then analyze, validate and generate.

~~~bash
uv run --locked polyglue analyze-sources --config account/module.yaml
uv run --locked polyglue validate --config account/module.yaml
uv run --locked polyglue generate --config account/module.yaml
~~~

Without `--target`, `validate` and `generate` process every target declared under `targets`. Here they write `account/generated/cpp` and `account/generated/kotlin`. Pass `--target cpp` to process one target, and `--output path` to write that target somewhere else. With `--json`, results and diagnostics are printed as JSON. Every failure exits with status 1 and prints a diagnostic with a symbolic code and source location.

## Module settings

| Key | Default | Meaning |
| --- | --- | --- |
| `module.name` | The manifest directory name with `-` replaced by `_` | Logical module name. Dot-separated segments must be IDL identifiers and cannot be reserved IDL words. `user-profile/module.yaml` defines `user_profile`. |
| `module.version` | Unversioned | Optional `MAJOR.MINOR.PATCH` version. |
| `sources` | `[idl/**/*.idl]` | Files or glob patterns relative to the manifest. Every selected file belongs to this module. |
| `excludes` | `[]` | Files or patterns removed from `sources`. |
| `dependencies.<alias>.path` | Required per dependency | Path to another module's `module.yaml`. Its IDL is analyzed with its own settings. |
| `dependencies.<alias>.version` | No constraint | Exact version the dependency's `module.version` must match. |

The alias in `dependencies` is local to the manifest. It never renames the dependency's logical module, so IDL imports always use the dependency's module name, such as `import domain.User;`.

## Target settings

A block under `targets` declares that target and holds its settings. An empty block such as `swift: {}` declares the target with all defaults.

| Key | Default | Meaning |
| --- | --- | --- |
| `targets.<target>.output` | `generated/<target>` | Output directory relative to the manifest. It must use plain directory names inside the module directory. The command line `--output` overrides it. |
| `targets.c.prefix` | `polyglue_` followed by the module name in snake case | Prefix of every generated C ABI symbol. Every target uses the same C ABI, so this prefix applies to all targets of the module. It must be lowercase snake case and cannot be `polyglue`. |
| `targets.cpp.namespace` | The module name segments joined by `::` | Public C++ namespace. See [native generation](native-generation.md). |
| `targets.cpp.naming.<category>` | See below | Case and affixes of public C++ names. |
| `targets.c.include_prefix`, `targets.cpp.include_prefix` | None, files at the output root | Publishes the umbrella headers as `include/<prefix>/<module>.h` and, for C++, `include/<prefix>/<module>.hpp`, where `<module>` is the last module segment in kebab-case. The prefix uses lowercase path segments of letters, digits, `_` and `-`, at most eight deep. Consumers add `<output>/include` to their include path and include `<app/store/store.hpp>`. |
| `targets.objc.module` | The module name in PascalCase | Clang module name. See [Objective-C generation](objc-generation.md). |
| `targets.objc.prefix` | `PolyGlue` followed by the module name in PascalCase | Objective-C class prefix. An empty string emits unprefixed names. |
| `targets.kotlin.package` | `polyglue.generated.<module>` | Kotlin package. It cannot start with `java` or `kotlin`. See [Kotlin generation](kotlin-generation.md). |
| `targets.dart.package` | `polyglue_generated_<module>` | Dart package name written to the generated `pubspec.yaml`. See [Dart generation](dart-generation.md). |

The supported target names are `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart` and `wasm`. The `wasm` target also writes the JavaScript module and TypeScript declarations. Unknown keys and invalid values fail with the key path, and nothing is written.

## C++ naming

`targets.cpp.naming` changes the public C++ names without changing the logical IDL names, the C ABI or the ABI digests. Each category takes a case style, as a shorthand or as `case`, plus an optional `prefix` and `suffix`. An empty affix removes an inherited one.

| Category | Default | Inherits from |
| --- | --- | --- |
| `types` | PascalCase | Built-in default |
| `records`, `interfaces`, `enums`, `flags`, `callbacks` | PascalCase | `types` |
| `methods` | camelCase | Built-in default |
| `async_methods` | camelCase | `methods` |
| `fields`, `parameters` | camelCase | Built-in default |
| `enum_values` | PascalCase | Built-in default |
| `constants` | SCREAMING_SNAKE_CASE | Built-in default |

The case styles are `PascalCase`, `camelCase`, `snake_case` and `SCREAMING_SNAKE_CASE`. Affixes use ASCII letters, digits and underscores, and a name that is not a valid C++ identifier fails with `NATIVE_NAME`.

~~~yaml
targets:
  cpp:
    naming:
      types: {suffix: Model}
      interfaces: {prefix: I, suffix: ""}
      methods: snake_case
~~~

Here `record User` becomes `UserModel`, `interface Store` becomes `IStore` and `findUser` becomes `find_user`. Each module's own settings name its declarations. Module-level `naming` and the naming settings of the other targets are not implemented yet and fail as unknown keys.

## Compiler limits

`compiler.limits` bounds the input of one invocation. Every key is optional and takes a positive integer.

| Key | Default | Bounds |
| --- | --- | --- |
| `max_text_input_bytes` | 16777216 | Each IDL file |
| `max_total_input_bytes` | 268435456 | All IDL files of the invocation |
| `max_syntax_depth` | 256 | Nesting of brackets in one file |
| `max_declarations` | 100000 | Declarations of all modules |
| `max_specializations` | 10000 | `specialize` declarations |
| `max_specialization_depth` | 128 | One chain of specializations that refer to each other |

~~~yaml
compiler:
  limits:
    max_syntax_depth: 64
~~~

Both the project YAML and module YAML files accept the block. Each limit takes the smallest value declared by the project and every module in the invocation, including dependencies, so a module can only tighten a limit. An overrun names the module chain that brought the file in, or the chain of specializations.

YAML values use the YAML 1.2 core spellings. `true`, `false`, `null` and plain decimal integers are typed, and a key accepts them only where this reference allows them. Spellings such as `yes`, `on`, `0x10` and `1_000` fail with a hint, so quote them when you mean text. A quoted number such as `"256"` is a string and is rejected where an integer is required.

## Several modules

A `polyglue.yaml` project file lists module manifests, resolved relative to the project file. Optional `project` metadata holds a name and version. With no `--config` argument, the CLI reads `polyglue.yaml` in the current directory.

~~~yaml
modules:
  - domain/module.yaml
  - repository/module.yaml
~~~

`analyze-sources`, `validate` and `generate` process every listed module and its dependency closure. Each module uses its own targets, names and output directories, so generating modules together or separately writes the same files. A `module.yaml` passed to `--config` generates only that module and reads its dependencies to resolve imports. `--output` needs a module YAML and one target. Every plan is validated before the first file is written. C and C++ bindings may refer to declarations of a dependency. The dependency must set `include_prefix` for that target, the importing header includes the dependency's umbrella header, and imported types keep the dependency's C names and C++ namespace, so nothing is declared twice. Generate each module into its own output and put every `include` directory on the include path. See `examples/native-modules`. The other targets still reject references to another module with `NATIVE_UNSUPPORTED`.

## Local verification

~~~bash
make lint test
make dist
~~~

The test command verifies exact statement and branch coverage for every Python production file. The distribution command builds the generator wheel and source distribution under `dist/`.
