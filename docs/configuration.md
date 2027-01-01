# ⚙️ Configuration

PolyGlue has one configuration file: `module.yaml`. It sits next to your IDL files and says which files to read and which languages to generate. Every setting is optional. This page explains the idea first and then lists every setting.

## ⚙️ What a Module Is

A module is one `module.yaml` and the IDL files it selects. It is the unit PolyGlue generates: one module becomes one C++ namespace, one Swift module, one Kotlin package and so on.

The module has a name, set by `module.name`. The name is used in two places:

- **IDL imports.** Another module imports your types with that name, for example `import greetings.Greeting;`.
- **Default names in each language.** If you do not set a C++ namespace or a Kotlin package, PolyGlue derives it from the module name.

The settings under `targets` only rename the generated code of one language. They never change the module name, so imports between modules keep working when you rename a namespace or a package.

Most apps need a single module. Use several modules only when separate libraries share types, for example a `domain` library with records that an `app` library uses. See [Several modules](#-several-modules).

## ⚙️ A Complete Example

📄 **YAML · Declare the Greetings Module**

```yaml
module:
  name: greetings
  version: 1.0.0
sources:
  - idl/*.idl
excludes:
  - idl/experimental.idl
targets:
  cpp:
    namespace: app::greetings
  swift: {}
  kotlin:
    package: com.example.greetings
    output: android/generated
```

Copy the support library once, then generate every declared target:

💻 **Shell · Generate Every Target of the Module**

```bash
polyglue support --config greetings/module.yaml
polyglue generate --config greetings/module.yaml
```

## ⚙️ Commands

| Command | What it does |
| --- | --- |
| `polyglue analyze-sources --config module.yaml` | Reads and checks the IDL files without choosing a language |
| `polyglue validate --config module.yaml` | Checks that every declared target can generate the module, without writing files |
| `polyglue generate --config module.yaml` | Writes the code for every declared target |
| `polyglue generate --config module.yaml --target cpp` | Writes one target only |
| `polyglue generate --config module.yaml --target cpp --output build/cpp` | Writes one target to another folder |
| `polyglue generate --config polyglue.yaml` | Writes every module and every target of a project |
| `polyglue generate --config polyglue.yaml --module shop --target kotlin --output build/kotlin` | Writes one module of a project to another folder |
| `polyglue generate --config module.yaml --warnings-as-errors` | Fails when the IDL has a warning, such as an unused import, before it writes any file |
| `polyglue support --config polyglue.yaml` | Copies the support library to `project.support`, in place of an older copy |
| `polyglue config --config module.yaml` | Prints every setting your YAML files set, with its file and line, and the name, sources, excludes and output folders of each module, marked `default` when no file sets them |
| `polyglue schema` | Prints the schema of every setting as JSON: path, scope, type, allowed values, default and merge rule |

Add `--json` to print results and errors as JSON. A failure exits with status 1 and prints an error code with the file and line, such as `demo.idl:3:12: NATIVE_UNSUPPORTED: ...`.

PolyGlue only writes code. Your app compiles it with its own build, and [Build the Generated Code](build-integration.md) shows how on each platform.

### 📁 What Generate Writes

Each module has one folder, `generated`, with one folder per language:

📁 **Files · The Code of a Module**

```text
modules/cart/
  module.yaml
  idl/
  generated/
    c/shop/cart/        The C API, for C and Swift
    cpp/shop/cart/      The C++ API
    java/  kotlin/  objc/  swift/  js/  dart/  python/  csharp/
    bridge/             Internal C++ code that connects the languages
```

- **`c`** and **`cpp`** hold one header for each type. Your C and C++ code includes only these headers. The folder `internal` inside `c` holds the C++ code behind the C API.
- **`bridge`** holds the C++ code that connects your classes to the other languages. Inside it, `common` serves every language, `jni` serves Java and Kotlin, and `wire` serves Dart, C# and JavaScript. It compiles with your app, and you never open it.
- Every other folder holds the language it is named after, with one file for each type. JavaScript has one file for the module, and its TypeScript declarations.
- **Swift, Kotlin, Java, Dart and C#** keep a type and the code that connects it to C++ in the same file. Your API comes first, and what is below it stays out of your way: Kotlin makes it `private`, Swift and Java do not make it `public`, C# puts it in the namespace `Internal`, and the Dart package does not export it.
- **C, C++ and Objective-C** keep that code in the folder `internal` or `bridge`, because whoever includes a header sees everything in it.
- **A folder `internal`** holds that code in C, Objective-C and Python. In the other languages it holds only what belongs to no type of the module, such as the adapter of an [external type](external-types.md). No app opens it.
- **Your API uses the types of the language.** A type of the support appears only where the language has none, such as a shared buffer, and in the C and C++ headers.

The folder of the headers follows the name of the module. A declaration `Cart` of the module `shop.cart` has the header `shop/cart/Cart.hpp`, so you write `#include <shop/cart/Cart.hpp>`. Each declaration has one header, and you include the ones you use.

Put the generated code and the [support folder](#-the-support-folder) in Git. Then your project builds on a machine without PolyGlue.

### 📒 The Manifest

PolyGlue keeps the list of the files it wrote in one `polyglue-manifest.json` beside the YAML you generate from. Put it in Git too. It also leaves a lock file, `.polyglue.lock`, which does not belong in Git:

📄 **Text · `.gitignore`**

```text
.polyglue.lock
```

- **You edit a generated file.** The next `generate` stops instead of overwriting your change. Pass `--overwrite-owned` to replace it anyway.
- **The IDL no longer produces a file.** `generate` deletes it. When you edited that file, `generate` stops with `OUTPUT_RETIRED`, so you can move your change to a file of your own.
- **You add a file of your own, or the system adds one, such as `.DS_Store`.** PolyGlue leaves it alone. It stops only when your file has the name of a file it needs to write.
- **You remove a module or a target from the YAML.** A run of the whole project deletes its generated files. A run with `--module`, `--target` or `--output` touches only what you name.
- **You keep two YAML files in one folder.** They share the manifest, so a full run of one deletes what the other generated. Give each YAML its own folder.
- **Something fails.** Every module is rendered before the first file changes, and a failed write puts the old files back.

`validate` also plans every file the targets would write. Two declarations whose files differ only by letter case, or a file name Windows reserves such as `Con.kt`, fail before anything is written. So do two modules whose folders are the same or one inside the other.

When nothing changed and the generated files are intact, `generate` leaves them untouched. It compares the IDL files, the settings, the templates, the place of the support folder and the generator version, also for every module you depend on. A target with a formatter is always generated again, because PolyGlue cannot see the files the formatter reads, and identical files still stay untouched.

## 📥 Module Settings

| Key | Default | Meaning |
| --- | --- | --- |
| `module.name` | The folder name of `module.yaml`, with `-` replaced by `_` | The module name used by imports and default names. Dotted names such as `app.domain` are allowed. The folder of its headers is named after it, such as `shop/` or `app/domain/`. Choose a name of your product, because a folder such as `net` can hide headers of the system. A name that is also a C function, such as `time`, needs another `targets.cpp.namespace`. |
| `module.version` | No version | A `MAJOR.MINOR.PATCH` version that dependent modules can require. It is also the version of the generated Dart package. |
| `module.binary` | The module name in snake_case | The app binary, in snake_case, when this module YAML is the one you generate. See [The App Binary](#-the-app-binary). |
| `sources` | `[idl/**/*.idl]` | IDL files or patterns, relative to `module.yaml`. A path may leave its folder, such as `../shared/cart.idl`. `**` stands alone between slashes, and a pattern you write must match at least one file. |
| `excludes` | `[]` | Files or patterns removed from `sources`. |
| `dependencies.<alias>.path` | None | The `module.yaml` of a module whose types you import. |
| `dependencies.<alias>.version` | Any version | The exact version the dependency must declare. |
| `external_types` | `[]` | External type descriptors, relative to `module.yaml`. PolyGlue validates each descriptor and records its name, version and hash in the generated manifest. The IDL uses an external type on a target whose descriptor sets `expose_representation: true`, where it generates as its representation. On C++, Kotlin, Java, Swift, Objective-C, Dart, JS/TS, Python and C#, an adapter converts it as an argument or result of an operation, inside records, variants, optional values, lists, results and map values, and in callbacks and streams. A Swift adapter compiles into the generated Swift module, and a Dart adapter lives in the app package that `targets.dart.implementations` names. The `wasm` mapping names its type and its adapter as exports of one ES module each. The `python` mapping names them as members of one importable module each, and only the adapter's module may import the generated package. The `csharp` mapping gives full names such as `App.Maps.GeoPoint`, without imports. The `dart` mapping also serves Dart Web. See [External types](external-types.md). |
| `formatting.indent` | Four spaces | Spaces per indentation level in generated sources. Alignment below one level stays as it is, and JSON and YAML files keep their indentation. |
| `formatting.indent_style` | `spaces` | `tabs` writes one tab per indentation level. |
| `formatting.line_endings` | `lf` | `crlf` writes Windows line endings in every generated file of the module. |
| `formatting.final_newline` | `true` | `false` leaves the last line of every generated file without a line ending. |
| `formatting.line_length` | No limit | Longest line, from 80 to 320 columns, where a line has a place to break. |
| `formatting.max_blank_lines` | The template's own blank lines | Most blank lines in a row, from 0 to 2. |
| `formatting.brace_style` | The template's own style: the next line in C#, the same line elsewhere | `same_line` or `next_line`, on the targets listed in [Formatting](#-formatting). |
| `formatting.quotes` | The template's own quotes | `single` or `double`, on the targets listed in [Formatting](#-formatting). |
| `formatting.sort_imports` | `false` | Whether each block of imports is sorted, on the targets listed in [Formatting](#-formatting). |
| `file_header.generated_warning` | `true` | Starts every generated source with a comment that says PolyGlue generated it. |
| `file_header.copyright` | None | A copyright line added to the header. It is one line of text. |
| `file_header.license` | None | A license identifier, written as `SPDX-License-Identifier: <license>`. It is one line of text. |
| `file_header.include_generator_version` | `false` | Adds the PolyGlue version to the header. |
| `file_header.include_source_path` | `false` | Adds the `sources` patterns of the module to the header. |
| `naming.acronyms` | See [Naming](#-naming) | Words that stay together in public names, such as `HTTP`. The list replaces the default one. |
| `naming.<category>` | See [Naming](#-naming) | Case style and affixes of public names in every target. |
| `naming.files` | See [File Names](#-file-names) | Case style and affixes of the generated files of every target. |

## ⚙️ Target Settings

Each block under `targets` turns on one language. An empty block such as `swift: {}` uses all defaults. The target names are `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python` and `csharp`. The `wasm` target also writes the JavaScript module and TypeScript declarations.

| Key | Default | Meaning |
| --- | --- | --- |
| `targets.<target>` | Not generated | Turns on one target. `{}` uses every default. |
| `targets.<target>.output` | `generated`, or the folder `project.output` gives the module | Output folder, relative to `module.yaml` and inside its folder. `--output` overrides it. |
| `targets.c.prefix` | The module name in snake_case, with `.` replaced by `_` | Prefix of every C symbol. The names of the Objective-C headers start with it too, and so do the native functions behind Swift, Dart, C# and JavaScript. It cannot be `polyglue` or start with `polyglue_`, because the support library owns those names. |
| `targets.cpp.namespace` | The module name in snake_case, with `.` replaced by `::` | C++ namespace. |
| `targets.<named>.naming.acronyms` | The module `naming.acronyms`, see [Naming](#-naming) | Acronyms of one target's public names. The list replaces the module's. |
| `targets.<named>.naming.<category>` | The module `naming`, see [Naming](#-naming) | Case style and affixes of one target's public names. `<named>` is `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python` or `csharp`. |
| `targets.<files>.naming.files` | The module `naming.files`, see [File Names](#-file-names) | Case style and affixes of one target's generated files. `<files>` is `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` or `csharp`. |
| `targets.swift.argument_labels` | None | Swift argument label settings. |
| `targets.swift.argument_labels.policy` | `parameter_names` | Swift argument labels: `parameter_names` labels every argument with its name, `omit_first` omits the first label and `omit_all` omits every label. `@swift.label` and the labels of `@swift.name` win over the policy. |
| `targets.objc.module` | The module name in PascalCase | Clang module name for Objective-C and Swift imports. |
| `targets.swift.module` | The module name in PascalCase | Swift module name. Modules that import this one write `import` with it, so compile the generated Swift with the same `-module-name`. A Swift keyword such as `protocol`, or `Swift` itself, is rejected. |
| `targets.objc.prefix` | The module name in PascalCase | Objective-C class prefix. An empty string means no prefix. |
| `targets.objc.cancellable` | `false` | `true` adds a `start` method beside each async operation of a class that Objective-C only calls. It returns a call that can be cancelled. See [Cancellation](languages/objective-c.md#-cancellation). |
| `targets.objc.swift_names` | All `true` | Swift importer names for the Objective-C headers. |
| `targets.objc.swift_names.enabled` | `true` | Emit `NS_SWIFT_NAME` and `NS_SWIFT_ASYNC_NAME` for the Swift importer. `false` removes only this importer metadata, so Swift sees the Objective-C spellings. |
| `targets.objc.swift_names.remove_prefix` | `true` | Drop the Objective-C class prefix and the naming prefix from the Swift type names. `false` keeps them. |
| `targets.objc.swift_names.remove_suffix` | `true` | Drop the naming suffix, such as `Protocol` from `targets.objc.naming`, from the Swift type names. `false` keeps it. An explicit `@objc.name` is never shortened. |
| `targets.java.package` | The module name in snake_case | Java package. It cannot start with `java` or `kotlin`, and no part of it can be a Java keyword such as `native`. |
| `targets.java.parcelable` | `false` | `true` makes every generated Java record and variant implement `android.os.Parcelable`. See [Put Records in a Bundle](languages/java.md#-put-records-in-a-bundle). |
| `targets.kotlin.package` | The module name in snake_case, or the Java package plus `.kotlin` when the module also declares Java | Kotlin package. It cannot start with `java` or `kotlin`, and when the module also declares Java it must differ from the Java package. |
| `targets.kotlin.model_source` | `java` when the module also declares Java, otherwise `kotlin` | Which JVM target declares the records, enums, flags and variants. With `java`, the Kotlin bindings use the Java classes, so Java and Kotlin share one class for each model in one app. Java then also declares the public constants, and Kotlin reads them from the Java class, such as `ShopConstants`. With `kotlin`, each target declares its own, which suits a module whose Java and Kotlin bindings run in separate apps. `java` needs a `java` target. |
| `targets.kotlin.parcelable` | `false` | `true` makes every generated Kotlin record and variant implement `android.os.Parcelable`. When Java declares the records, set `targets.java.parcelable`. See [Put Records in a Bundle](languages/kotlin.md#-put-records-in-a-bundle). |
| `targets.wasm.module` | The relative path of the generated script | The ESM specifier that importing modules write to import this module's JavaScript, a package name or a path relative to the importing script. |
| `targets.wasm.implementations` | None | The module that exports the JavaScript classes the IDL names with `@javascript.implementation`, written as the generated JavaScript imports it: a package name or a path relative to the generated module. Required when the module names a JavaScript implementation. See [Named Implementations](languages/javascript.md#-named-implementations). |
| `targets.dart.package` | The module name in snake_case, with `.` replaced by `_` | Dart package name in the generated `pubspec.yaml`. A word Dart reserves, such as `class`, is rejected. |
| `targets.dart.integer_profile` | `portable` | `portable` maps `int64` and `uint64` to `BigInt` on every platform. `native` maps `int64` to `int` for a package that only runs on native platforms, while `uint64` stays `BigInt`. |
| `targets.dart.web` | `false` | The Dart package also runs in the browser. `polyglue support` then copies the JavaScript that loads the app binary, and an interface cannot name both a Dart and a JavaScript implementation. It needs `integer_profile: portable`. See [Dart Web](languages/dart.md#-dart-web). |
| `targets.dart.implementations` | None | The Dart library that defines the classes the IDL names with `@dart.implementation`, as a path relative to the module YAML. It must sit in the `lib` folder of the app package, and the generated package depends on that package by path. Required when the module names a Dart implementation or has a Dart adapter for an external type. See [Named Implementations](languages/dart.md#-named-implementations). |
| `targets.python.package` | The module name in snake_case | The Python package name. It must be snake_case and not a Python keyword. |
| `targets.csharp.namespace` | The module name in PascalCase | C# namespace of the generated types. |
| `targets.<target>.file_header` | The module `file_header` | Header settings for one target. |
| `targets.<target>.formatter` | No formatter | An external formatter that runs on the generated sources before they are written. See [External formatter](#-external-formatter). |
| `targets.<target>.formatter.command` | None | The executable and its arguments as a list. PolyGlue appends the paths of the generated sources and never uses a shell. |
| `targets.<target>.formatter.timeout` | `60` | Seconds the formatter may run before generation fails. |
| `targets.<target>.formatting` | The module `formatting` | Formatting for one target. Each key wins over the module key. |
| `targets.<target>.file_header.<header>` | The module `file_header` key | One header key for one target, which wins over the module key. |
| `targets.<target>.templates.directory` | None | Folder searched for custom templates. See [Custom templates](templates.md). |
| `targets.<target>.templates.overrides.<template>` | None | File that replaces one built-in template, keyed by its template ID. |
| `targets.<target>.templates.inherit_builtin` | `true` | Whether templates without a custom file come from the built-in catalog. |

Unknown keys and invalid values stop the command with the key path and the line of that key in the YAML file. Nothing is written.

## 📐 Formatting

Generated sources follow the conventions in their templates. Change the indentation, line endings and final newline under `formatting`, for the whole module or for one target:

📄 **YAML · Set Indentation and Line Endings**

```yaml
formatting:
  indent: 2
  line_endings: crlf
targets:
  swift:
    formatting:
      indent_style: tabs
```

Indentation is rescaled level by level, so alignment inside a level stays as it is. JSON and YAML files keep their indentation. Without `formatting`, each source keeps the layout of its template.

Five more options change the layout of the generated sources:

📄 **YAML · Set Line Length, Blank Lines, Braces, Quotes and Imports**

```yaml
formatting:
  line_length: 100
  max_blank_lines: 1
targets:
  cpp:
    formatting:
      brace_style: next_line
  dart:
    formatting:
      quotes: double
      sort_imports: true
  swift: {}
```

| Layout | What the option does | Targets |
| --- | --- | --- |
| Line length | `line_length` breaks a longer line after a comma, an opening parenthesis or a logical operator | Every target |
| Blank lines | `max_blank_lines` removes blank lines above this number in a row | Every target |
| Braces | `brace_style` puts the opening brace of a block, with `else` and `catch`, on the next line or on the same line | `c`, `cpp`, `objc`, `java`, `dart`, `csharp` |
| Quotes | `quotes` writes text in single or double quotes | `dart`, `wasm`, `python` |
| Imports | `sort_imports` sorts each block of consecutive imports by path | `dart`, `wasm`, `csharp` |

- A target that cannot honor an option fails with `CONFIG_VALUE`, also when the option comes from the module `formatting`. Set such an option under `targets.<target>.formatting` of the targets that honor it.
- In Swift, Kotlin and JavaScript a line break can end a statement, so they have no `brace_style`. C, C++ and Objective-C have no `sort_imports`, because the order of includes can carry meaning, and the imports of Swift, Java, Kotlin and Python are already sorted or absent.
- Comments, macros and other preprocessor lines never change, and only `quotes` changes how a text literal is written. A line with no place to break, such as a long comment, stays longer than `line_length`.
- `quotes` leaves a text that contains a quote as it is, so no escape changes. A brace that opens a value or is inside the parentheses of a call stays on its line.
- The C headers follow the options of `targets.c`, also when only Swift uses them. The code in `bridge` follows those of `targets.cpp` and the code in `c/internal` those of `targets.c`. The C++ code behind Python follows C++, and the internal code of Objective-C the options of `targets.objc`. Support files never change.
- A custom template that renders an unfinished text or comment fails with `FORMATTING_SOURCE`.

## 📐 External Formatter

A target can run a formatter you choose, such as clang-format or swift-format, on its generated sources before PolyGlue writes them:

📄 **YAML · Run clang-format After Generation**

```yaml
targets:
  cpp:
    formatter:
      command: [clang-format, -i, --style=file]
      timeout: 60
```

`command` is the executable and its arguments. PolyGlue appends the paths of the generated sources, runs it from the folder of `module.yaml` with no shell and a small set of environment variables, and then writes the result. The sources are copies in a temporary folder beside `module.yaml`, so the formatter finds a style file such as `.clang-format` there or in a folder above. A command with a slash, such as `tools/format`, is a path relative to `module.yaml`, and any other name is searched in `PATH`. Support files and manifests are never formatted. If the formatter is missing, fails, deletes a source or runs longer than `timeout` seconds, generation fails and nothing is written. The executable, the version it reports with `--version` and its arguments are part of the input fingerprint.

## ✏️ Naming

`naming` changes the case and affixes of the public names of every target. `targets.<target>.naming` changes one target and wins over the module setting one property at a time, so a target can change only a prefix and keep the module's case. The IDL names and the C layer do not change.

📄 **YAML · Add a Suffix to Generated Type Names**

```yaml
naming:
  types: {suffix: Model}
targets:
  cpp:
    naming:
      interfaces: {prefix: I, suffix: ""}
      methods: snake_case
  kotlin: {}
```

With this, `record User` becomes `UserModel` in C++ and Kotlin, `interface Store` becomes `IStore` in C++ and `findUser` becomes `find_user` in C++.

| Category | Default | Inherits from |
| --- | --- | --- |
| `types` | PascalCase | |
| `records`, `interfaces`, `enums`, `flags`, `callbacks` | PascalCase | `types` |
| `methods` | camelCase | |
| `async_methods` | camelCase | `methods` |
| `fields`, `parameters` | camelCase | |
| `enum_values` | PascalCase | |
| `constants` | SCREAMING_SNAKE_CASE | |

The case styles are `PascalCase`, `camelCase`, `snake_case` and `SCREAMING_SNAKE_CASE`. A name annotation such as `@kotlin.name` always wins over the naming settings. Some targets start from their own defaults. Swift and Dart spell enum cases and constants in camelCase, and the variant cases of Dart are classes in PascalCase. Java and Kotlin spell enum and flags constants in SCREAMING_SNAKE_CASE, and their variant cases are classes in PascalCase. Python spells methods, fields and parameters in snake_case and enum members in SCREAMING_SNAKE_CASE. C# spells methods, properties and constants in PascalCase and adds `Async` to async operations. Objective-C spells constants in PascalCase.

Acronyms stay one word when a name changes case. The default list is `HTTP`, `URL`, `UUID`, `ID`, `GPU`, `XML`, `JSON`, `API`, `RGBA` and `IPv6`. Your own `acronyms` list replaces it, so repeat the default words you still need.

📄 **YAML · Add an Acronym**

```yaml
naming:
  acronyms: [HTTP, URL, ID, OAuth]
```

With this, `refreshOAuthToken` becomes `refresh_oauth_token` in Python. Without it, the name becomes `refresh_o_auth_token`. The names in C always use the default list.

## 📄 File Names

`naming.files` changes the names of the generated files, and every include and import follows. It accepts the case styles of [Naming](#-naming) and `kebab-case`, with a prefix and a suffix:

📄 **YAML · Name the Generated Files**

```yaml
naming:
  files: snake_case
targets:
  cpp:
    naming:
      files: {case: PascalCase, suffix: Api}
  kotlin: {}
```

With this, the module `shop` with the interface `OrderDetail` writes `shop/OrderDetailApi.hpp` in C++, `shop/order_detail.h` in C and `order_detail.kt` in Kotlin. Without `naming.files`, each target keeps the names of its language, such as `shop/OrderDetail.hpp`, `OrderDetail.kt` and `shop_order_detail.dart`.

| Language | Follows the setting | Keeps its name |
| --- | --- | --- |
| C | Every C header | |
| C++ | Every `.hpp` header | |
| Swift | Every Swift source and the files that create the implementations | `module.modulemap` and `module.c` |
| Objective-C | Every header and source | `module.modulemap` |
| Kotlin | Every Kotlin source | |
| Dart | Every library below `lib/src` | The package entry, which has the name of the package |
| JavaScript and TypeScript | The JavaScript module and its declarations | |
| C# | Every C# source | |
| Java and Python | Nothing of its own | Every Java source and Python module |

- Java requires a public type in a file with its name, and Python imports a module by the name of its file, so `targets.java.naming.files` and `targets.python.naming.files` fail with `CONFIG_VALUE`.
- C and Swift use the same C headers, so only `naming.files` and `targets.c.naming.files` name them. The code in `bridge`, such as `bridge/jni/kotlin/shop/OrderView.cpp`, and the internal code of Python follow the setting of C++. The code in `c/internal` follows that of C, and the code in `objc/internal` that of Objective-C.
- The folders of the headers follow the module name, and `pubspec.yaml` and `polyglue-manifest.json` keep their names.
- Two declarations that get one file name fail with `NATIVE_NAME`, also when the names differ only by case.
- After a change of the setting, the files with the old names leave.

## 📥 Several Modules

When two libraries share types, give each its own module and declare the dependency.

📄 **YAML · Declare the Domain Module**

```yaml
# domain/module.yaml
module:
  name: domain
sources: [user.idl]
targets:
  cpp: {}
```

📄 **YAML · Declare the Repository Module**

```yaml
# repository/module.yaml
module:
  name: repository
sources: [repository.idl]
dependencies:
  domain:
    path: ../domain/module.yaml
targets:
  cpp: {}
```

📄 **IDL · Import the User Into the Repository**

```idl
import domain.User;

interface UserRepository {
    find(id: uint64): User;
}
```

The imported types are not generated again. The repository code includes the headers of the domain, such as `<domain/User.hpp>`, so put the `cpp` folder of both modules on the include path, and the `c` folder when you use the C API. Imports between modules work in every language.

To generate several modules with one command, list them in a `polyglue.yaml` project file. Without `--config`, the command reads `polyglue.yaml` in the current folder.

📄 **YAML · List Both Modules in a Project**

```yaml
modules:
  - domain/module.yaml
  - repository/module.yaml
```

| Key | Default | Meaning |
| --- | --- | --- |
| `modules` | None, required in a project | The `module.yaml` files to generate. Their dependencies are included. |
| `project.name` | None | A name for the project. |
| `project.version` | No version | A `MAJOR.MINOR.PATCH` version of the project. |
| `project.binary` | The project name in snake_case, or the first listed module name in snake_case when the project has no name | The app binary, in snake_case. See [The App Binary](#-the-app-binary). |
| `project.output` | Each module writes to the folder of its own YAML | One folder for the whole project, relative to `polyglue.yaml` and inside its folder, so a path such as `../build` is refused. A module goes to `<output>/<module>`, where a module `app.shop` has the folder `app-shop`. A `targets.<target>.output` in a module still wins. |
| `project.support` | The `support` folder in `project.output`, or in `generated` beside the project YAML | The folder of the PolyGlue support library, relative to `polyglue.yaml` and inside its folder. See [The Support Folder](#-the-support-folder). |

A project file can also set `compiler.limits`, which then applies to every module.

This is a project that keeps everything in its modules, the generated code and the code you write apart:

📁 **Files · An SDK With Two Modules**

```text
polyglue.yaml
polyglue-manifest.json
modules/
  support/              The support library, copied by one command
  domain/
    module.yaml
    idl/
    generated/          Written by PolyGlue
    implementation/     Written by you
  repository/
    module.yaml
    idl/
    generated/
    implementation/
```

With `project.output`, the generated code goes below one folder instead:

📄 **YAML · Gather the Code of a Project**

```yaml
project:
  name: accounts
  output: generated
modules:
  - domain/module.yaml
  - repository/module.yaml
```

📁 **Files · The Folders of the Project**

```text
generated/
  domain/
    bridge/  cpp/  kotlin/
  repository/
    bridge/  cpp/  kotlin/
  support/
```

## 🧰 The Support Folder

The generated code uses a small support library. One command copies it into your project, with only the parts the languages of your modules need:

📄 **YAML · Choose the Support Folder**

```yaml
project:
  name: shop
  support: modules/support
modules:
  - modules/cart/module.yaml
```

💻 **Shell · Copy the Support Library**

```bash
polyglue support --config polyglue.yaml
```

📁 **Files · A Support Folder for C++, Kotlin and Swift**

```text
modules/support/
  c/  core/  cpp/       The runtime and its C and C++ headers
  jni/  jvm/            What Java and Kotlin share
  kotlin/
  swift/
  cmake/                Functions for a build with CMake
```

Keep the folder in Git with the rest of your project. [Build the Generated Code](build-integration.md) lists what each platform compiles from it.

### 🔄 Update to a New Version

After you install another version of PolyGlue, run both commands again:

💻 **Shell · Update the Support Library and the Code**

```bash
polyglue support --config polyglue.yaml
polyglue generate --config polyglue.yaml
```

- The first command deletes the folder and writes the new one, also when you changed files in it. So never edit it or keep files of your own there.
- PolyGlue only replaces a folder it wrote itself. Any other folder stays as it is, and the command stops with `OUTPUT_UNOWNED`.
- `generate` and `validate` stop with `SUPPORT_FOLDER` when the folder is missing or belongs to another version, so the two never mix. After you update PolyGlue, run `polyglue support` first. Run it again after you add a target, a Dart Web module or another app binary name.

## 💾 The App Binary

Every module of an app compiles into one native library, the app binary. You name it once: in `project.binary` of the project file, or in `module.binary` of the module YAML you generate when the app has one module. A module that a project lists, or a module another module depends on, cannot name it.

Name the binary after your product. Do not add a suffix such as `native`, `core` or `bridge`. That is also the default, so most apps set nothing. Set another name only when the operating system already has a library with that name, such as `vault.dll` on Windows, because its loader can open the system file instead of yours.

The name is in snake_case, such as `shop`. It is the file name on every platform: `libshop.so` on Android and Linux, `libshop.dylib` on macOS, `shop.dll` on Windows, the `shop` extension module in Python and `shop.wasm` with its Emscripten loader `shop.mjs` on the web. Dart opens it on iOS and macOS as the framework `shop.framework`, the name Flutter gives a plugin's native code. Build the library with this name.

A generated file can have the same name as the binary. Two languages keep the binary in a folder named `native`:

| Language | Where the binary goes | Why |
| --- | --- | --- |
| JavaScript and Dart Web | `native/shop.wasm` and `native/shop.mjs`, next to the `support` folder | The generated module can also be `shop.mjs`. |
| C# | `native/shop.dll`, next to the program | On Windows your program can also be `Shop.dll`. The binary can stay next to the program when no other file has its name. |

A Kotlin or Java app loads the binary itself with `System.loadLibrary("shop")` before its first call, as [Load the Library](languages/kotlin.md#-load-the-library) shows. In C#, Python and Dart, the first call opens it. When the file is missing, that call fails with `MissingBinary` and a message that names the file. Dart can open it early with `await PolyGlue.load()`.

On the web, JavaScript and Dart Web call `await PolyGlue.load()` once when the app starts, before any other call. The default location is the binary in the `native` folder next to the `support` folder, and you can pass another one so the app can show progress and handle a failure. A call before the load fails with `NotReady`. See the [JavaScript guide](languages/javascript.md#-load-the-module) and the [Dart guide](languages/dart.md#-dart-web).

Your build decides what goes into the binary on each platform. [Build the Generated Code](build-integration.md) shows it for each one.

To generate one module of a project into a folder of your choice, pass `--module` with `--output`:

💻 **Shell · Generate One Module for Kotlin**

```bash
polyglue generate --config polyglue.yaml --module shop --target kotlin --output build/kotlin
```

The full example is in [examples/native-modules](../examples/native-modules).

## 🔒 Input Limits

`compiler.limits` caps how much input one command reads. Use it to protect a build that reads IDL from untrusted places. A module can only lower a limit.

| Key | Default | Limit |
| --- | --- | --- |
| `max_text_input_bytes` | 16777216 | Size of one IDL file |
| `max_total_input_bytes` | 268435456 | Size of all IDL files |
| `max_syntax_depth` | 256 | Nesting depth in one file |
| `max_declarations` | 100000 | Declarations in all modules |
| `max_specializations` | 10000 | Concrete generic records, such as `Page<User>`, with or without a `specialize` |
| `max_specialization_depth` | 128 | Generic records one inside another on one path |

📄 **YAML · Set the Input Limits**

```yaml
compiler:
  limits:
    max_syntax_depth: 64
```

Two limits are fixed, because every type becomes part of generated names. A type can nest 16 levels and name 256 types, counted after its aliases and type arguments are expanded. A larger type fails with `TYPE_LIMIT`. Put a part of it in a record of its own.

## 🔒 YAML Rules

PolyGlue uses YAML 1.2. Only `true`, `false`, `null` and plain decimal numbers are typed. Values such as `yes`, `on` or `0x10` are rejected with a hint, so quote them when you mean text. Leave a setting out to use its default, because no setting accepts `null`. An empty `module.yaml` is valid and uses every default.

## 🚀 Next Steps

- [Getting started](getting-started.md)
- [IDL feature guide](idl-feature-guide.md)
- [Call code across languages](cross-layer-calls.md)
- [Custom templates](templates.md)
- [Diagnostics](diagnostics.md)
- [Troubleshooting](troubleshooting.md)
- [Annotations](annotations.md)
- [External types](external-types.md)
- [Memory and ownership](memory.md)
- [Runtime and ABI](runtime.md)
- [Examples](examples.md)
- [Threads and isolates](threading.md)
- [Test matrix](test-matrix.md)
- [Security review](security-review.md)
- [Cross-language acceptance](acceptance.md)
