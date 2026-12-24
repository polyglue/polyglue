# 🎨 Custom Templates

PolyGlue writes every generated file from a built-in Jinja2 template. You can replace any of them for one target of one module. The rest keep using the built-in templates.

## ⚙️ Configure Overrides

Add a `templates` block to the target in `module.yaml`:

📄 **YAML · Point C++ at Your Template Folder**

```yaml
targets:
  cpp:
    templates:
      directory: templates/cpp
      overrides:
        native/bindings.hpp.jinja: templates/special/header.jinja
      inherit_builtin: true
```

| Key | Default | Meaning |
| --- | --- | --- |
| `directory` | None | A folder of templates. A file at `<directory>/<template ID>` replaces that template. |
| `overrides` | None | A map from template ID to a template file. It wins over `directory`. |
| `inherit_builtin` | `true` | When `false`, PolyGlue uses no built-in template for this target, not even a partial. Every template the target needs must come from `overrides` or `directory`. |

PolyGlue looks up each template ID in this order:

1. The file named in `overrides`.
2. `<directory>/<template ID>`.
3. The built-in template, when `inherit_builtin` is `true`.

Includes and imports inside a template use the same lookup. So you can replace a single partial, such as `native/enums.h.jinja`, and every template that includes it uses your version.

Paths are relative to `module.yaml` and must stay inside its folder. Neither a `..` component nor a symlink can point elsewhere.

## 🎨 Declare the Render Model

Every custom template starts with the version of the render model it was written for:

📄 **Jinja · Declare Which Render Model a Template Uses**

```jinja
{# polyglue render-model 1 #}
```

The render model is the set of variables, filters and macros a template family receives. Each family has its own version:

| Family | Template IDs | Render-model version |
| --- | --- | --- |
| `native` | `native/...`, `native-async-provider.cpp.jinja`, `native-word-operations.cpp.jinja` and `tagged-word-codecs.cpp.jinja` | 1 |
| `swift` | `swift/...` | 1 |
| `objc` | `objc/...` | 1 |
| `java` | `java/...` | 1 |
| `kotlin` | `kotlin/...` | 1 |
| `dart` | `dart/...` | 1 |
| `flutter` | `flutter/...` | 1 |
| `csharp` | `csharp/...` | 1 |
| `wasm` | `wasm/...` | 1 |
| `javascript` | `javascript/...` | 1 |
| `python` | `python/...` | 1 |

A family's version changes when its variables, filters or macros change. A custom template without the line, or with another version, stops generation with `TEMPLATE_CONTRACT`. Update the template for the new model, then change its version line.

## 🎨 Wrap a Built-In Template

The `builtin/` prefix names the built-in template directly. Use it to add text around a template instead of copying it:

📄 **Jinja · Wrap a Built-in Template**

```jinja
{# polyglue render-model 1 #}
// Reviewed output of {{ plan.module | join(".") }}.
{% include "builtin/native/bindings.hpp.jinja" %}
```

The `builtin/` prefix works only while `inherit_builtin` is `true`.

The same works for partials: an override of a partial can `include`, `import` from or `extends` its built-in version. A template that reaches itself again through includes, imports or extends fails with `TEMPLATE_RECURSION`, and the message names every template in the cycle, such as `a.jinja -> b.jinja -> a.jinja`.

The templates `native/bindings.h.jinja` and `native/bindings.hpp.jinja` write the header of the module, once per module. The templates `native/declarations.h.jinja` and `native/declarations.hpp.jinja` write the header of each declaration, so text you add there appears in every one of them.

[examples/templates](../examples/templates) wraps one template for each target this way. Each wrapper adds one constant that a small check program in that language reads, and CI compiles and runs every check.

| Target | Template ID | Check |
| --- | --- | --- |
| C | `native/bindings.h.jinja` | `c/stamps-check.c` |
| C++ | `native/bindings.hpp.jinja` | `stamps-check.cpp` |
| Swift | `swift/bindings.swift.jinja` | `swift/StampsCheck.swift` |
| Objective-C | `objc/umbrella.h.jinja` | `objc/stamps-check.m` |
| Kotlin | `kotlin/record.kt.jinja` | `android/TemplateChecks.kt` |
| Dart | `dart/barrel.dart.jinja` | `dart/stamps_check.dart` |
| JS/TS | `wasm/bindings.mjs.jinja` and `wasm/bindings.d.mts.jinja` | `wasm/stamps-check.mjs` and `wasm/types-check.mts` |

## 🚨 Errors and the Manifest

PolyGlue checks the settings before it writes anything. Each of these stops the command with the key path:

- An unknown template ID in `overrides`.
- A missing file or folder.
- A path that leaves the module folder.
- A value of the wrong type.

A template that cannot be found, does not parse, uses an undefined variable or includes itself is an error too. PolyGlue never falls back to another template.

`polyglue-manifest.json` lists every template the generation loaded under `templates`, including partials and the built-in templates a wrapper includes. Each entry has its source and SHA-256 hash. The source is the path relative to `module.yaml` for a custom template and `builtin/<template ID>` for a built-in one. These hashes are part of the input fingerprint, so any changed template, custom or built-in, makes the next `generate` render again.

Templates are trusted input, like your build scripts. A custom template can produce code that does not compile, so build and test the output as you would any generated code.

## 🎨 Documentation and Deprecation in Templates

Every template can call two helpers. `notes` renders for the target being generated, and `c_notes` renders for the C header.

- `notes.doc(key, indent)` returns the declaration's `///` documentation as that language's comment, or an empty string.
- `notes.deprecated(key, indent)` returns that language's deprecation attribute, or an empty string.
- `notes.deprecates` tells whether the module deprecates anything.

A key is a C name: the C name of a record, enum, interface, callback or constant, or that name, a dot and the C name of a field, enum member or operation.

## 🎨 Template Catalog

The template ID is the template's path inside PolyGlue's `templates` folder. A partial is a template that other templates include or import. It renders with the variables of the template that includes it.

Every template can also use these helpers:

- The globals `c_scalar`, `cpp_scalar`, `c_string` and `members`.
- The filter `camel`.
- In C++, the filter `cpp_default`.
- In Swift, the filters `swift_default`, `swift_id` and `swift_type`.

| Template ID | Targets | Output | Render variables |
| --- | --- | --- | --- |
| `csharp/binding.cs.jinja` | `csharp` | One file per interface | `interface`, `profile` |
| `csharp/bindings.cpp.jinja` | `csharp` | One file, the native glue | `plan`, `profile` |
| `csharp/codecs.cs.jinja` | `csharp` | One file | `plan`, `profile` |
| `csharp/constants.cs.jinja` | `csharp` | One file when the module declares constants | `plan`, `profile` |
| `csharp/dispatcher.cs.jinja` | `csharp` | One file per interface C# implements | `interface`, `profile` |
| `csharp/enum.cs.jinja` | `csharp` | One file per enum or flags | `definition`, `profile` |
| `csharp/integration.props.jinja` | `csharp` | One MSBuild file per bundle | `assembly`, `identity`, `module`, `target` |
| `csharp/interface.cs.jinja` | `csharp` | One file per interface | `interface`, `profile` |
| `csharp/native.cs.jinja` | `csharp` | One file | `plan`, `profile` |
| `csharp/proxy.cs.jinja` | `csharp` | One file per interface C# implements | `interface`, `profile` |
| `csharp/record.cs.jinja` | `csharp` | One file per record | `profile`, `record` |
| `csharp/service.cs.jinja` | `csharp` | One file per interface with a service slot | `interface`, `profile` |
| `csharp/services.cs.jinja` | `csharp` | One file | `plan`, `profile` |
| `csharp/signature.jinja` | `csharp` | Partial | The including template's variables |
| `dart/adapter-code.dart.jinja` | `dart` | The code of each interface's adapter, which `dart/adapter.dart.jinja` receives as `code` | `interface`, `plan`, `profile` |
| `dart/adapter.dart.jinja` | `dart` | One file per interface | `code`, `imports`, `interface`, `library`, `plan`, `profile` |
| `dart/alias.dart.jinja` | `dart` | One file per `specialize` name | `alias`, `profile` |
| `dart/async-provider.cpp.jinja` | `dart` | Partial | The including template's variables |
| `dart/async.cpp.jinja` | `dart` | Partial | The including template's variables |
| `dart/barrel.dart.jinja` | `dart` | One file per module | `plan`, `profile` |
| `dart/bindings.cpp.jinja` | `dart` | One file per module | `plan`, `profile` |
| `dart/bindings.dart.jinja` | `dart` | One file per module | `plan`, `profile` |
| `dart/callback-adapter.dart.jinja` | `dart` | One file per callback | `interface`, `profile` |
| `dart/callback.dart.jinja` | `dart` | One file per callback | `interface`, `profile` |
| `dart/calls.dart.jinja` | `dart` | Partial | The including template's variables |
| `dart/constants.dart.jinja` | `dart` | One file per module with public constants | `plan`, `profile`, `members` |
| `dart/enum.dart.jinja` | `dart` | One file per enum or flags type | `definition` |
| `dart/flags.dart.jinja` | `dart` | One file per enum or flags type | `definition` |
| `dart/interface.dart.jinja` | `dart` | One file per interface | `interface`, `profile` |
| `dart/pubspec.yaml.jinja` | `dart` | One file per module | `plan`, `profile` |
| `dart/record.dart.jinja` | `dart` | One file per record, and one more Web file per record with `targets.dart.web` | `members`, `profile`, `record`, and `web` for the Web file |
| `dart/result.dart.jinja` | `dart` | Partial | The including template's variables |
| `dart/support-pubspec.yaml.jinja` | `dart` | One file per module without Dart dependencies | None |
| `dart/variant.dart.jinja` | `dart` | One file per variant | `members`, `profile`, `record` |
| `dart/web/bindings.dart.jinja` | `dart` | One file per module with `targets.dart.web` | `plan`, `web` |
| `dart/web/interface.dart.jinja` | `dart` | One file per interface with `targets.dart.web` | `interface`, `profile`, `web` |
| `flutter/barrel.dart.jinja` | `flutter` | One file per module | `plan`, `profile` |
| `flutter/pubspec.yaml.jinja` | `flutter` | One file per module | `plan`, `profile` |
| `javascript/package.json.jinja` | `javascript` or `typescript` | One file per module | `profile`, `stem` |
| `java/binding.java.jinja` | `java` | One file per interface | `interface`, `profile` |
| `java/callback-binding.java.jinja` | `java` | One file per callback | `interface`, `profile` |
| `java/callback.java.jinja` | `java` | One file per callback | `interface`, `profile` |
| `java/codecs.java.jinja` | `java` | One file per module with records, optionals, arrays, lists, sets or maps | `plan`, `profile` |
| `java/constants.java.jinja` | `java` | One file per module with constants | `members`, `plan`, `profile` |
| `java/enum.java.jinja` | `java` | One file per enum | `definition`, `profile` |
| `java/flags.java.jinja` | `java` | One file per flags type | `definition`, `profile` |
| `java/interface.java.jinja` | `java` | One file per interface | `interface`, `profile` |
| `java/package.java.jinja` | `java` | Partial | The including template's variables |
| `java/record.java.jinja` | `java` | One file per record | `members`, `profile`, `record` |
| `java/streams.java.jinja` | `java` | One file per module with operations that return streams | `plan`, `profile` |
| `java/variant.java.jinja` | `java` | One file per variant | `members`, `nested`, `profile`, `record` |
| `kotlin/alias.kt.jinja` | `kotlin` | One file per `specialize` name | `alias`, `profile` |
| `kotlin/arrays.kt.jinja` | `kotlin` | One file per module | `plan`, `profile` |
| `kotlin/async-consumer.cpp.jinja` | `kotlin` | Partial | The including template's variables |
| `kotlin/async-provider.cpp.jinja` | `kotlin` | Partial | The including template's variables |
| `kotlin/binding.kt.jinja` | `kotlin` | One file per interface | `interface`, `profile` |
| `kotlin/callback-binding.kt.jinja` | `kotlin` | One file per callback | `interface`, `profile` |
| `kotlin/callback.kt.jinja` | `kotlin` | One file per callback | `interface`, `profile` |
| `kotlin/constants.kt.jinja` | `kotlin` | One file per module with public constants | `members`, `plan`, `profile` |
| `kotlin/bindings.cpp.jinja` | `kotlin` | One file per module | `plan`, `profile` |
| `kotlin/enum.kt.jinja` | `kotlin` | One file per enum or flags type | `definition`, `profile` |
| `kotlin/flags.kt.jinja` | `kotlin` | One file per enum or flags type | `definition`, `profile` |
| `kotlin/integration.gradle.jinja` | `kotlin` | One Gradle snippet per bundle | `identity`, `module` |
| `kotlin/interface.kt.jinja` | `kotlin` | One file per interface | `interface`, `profile` |
| `kotlin/keyed.kt.jinja` | `kotlin` | One file per module with sets or maps | `plan`, `profile` |
| `kotlin/operation-codecs.cpp.jinja` | `kotlin` | Partial | The including template's variables |
| `kotlin/optionals.kt.jinja` | `kotlin` | One file per module | `plan`, `profile` |
| `kotlin/package.kt.jinja` | `kotlin` | Partial | The including template's variables |
| `kotlin/record-lists.kt.jinja` | `kotlin` | One file per module with lists of records, references, optionals or inner lists | `plan`, `profile` |
| `kotlin/record.kt.jinja` | `kotlin` | One file per record | `members`, `nested`, `profile`, `record` |
| `kotlin/registry.kt.jinja` | `kotlin` | One file per interface | `interface`, `profile` |
| `kotlin/results.kt.jinja` | `kotlin` | One file per module | `plan`, `profile` |
| `kotlin/snapshots.kt.jinja` | `kotlin` | Partial | The arguments of its macro |
| `kotlin/streams.kt.jinja` | `kotlin` | One file per module that returns streams | `plan`, `profile` |
| `kotlin/variant.kt.jinja` | `kotlin` | One file per variant | `members`, `nested`, `profile`, `record` |
| `kotlin/weak.kt.jinja` | `kotlin` | One file per interface that a `WeakRef` names | `interface`, `profile` |
| `native-async-provider.cpp.jinja` | `python`, `csharp` | Partial | The including template's variables |
| `native-word-operations.cpp.jinja` | `dart`, `wasm`, `python`, `csharp` | Partial | The including template's variables |
| `native/async-completion.h.jinja` | `c`, `cpp`, `swift`, `kotlin`, `dart` | Partial | The including template's variables |
| `native/async-delivery.h.jinja` | `c`, `cpp`, `swift`, `kotlin`, `dart` | Partial | The including template's variables |
| `native/async-operation.h.jinja` | `c`, `cpp`, `swift`, `kotlin`, `dart` | Partial | The including template's variables |
| `native/async-owned-result.h.jinja` | `c`, `cpp`, `swift`, `kotlin`, `dart` | Partial | The including template's variables |
| `native/bindings.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | One file per module. It includes the header of each declaration, except for `swift`, where it holds every declaration | `abi`, `checked_types`, `dependencies`, `external`, `guard`, `includes`, `module`, `plan`, `units` |
| `native/bindings.hpp.jinja` | `cpp` | One file per module, which includes the header of each declaration | `c_header`, `plan`, `units` |
| `native/callback.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/checked-arguments.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/constants.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/constants.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/declarations.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | One file per declaration. For `swift`, a partial of `native/bindings.h.jinja` | `abi`, `checked_types`, `dependencies`, `external`, `guard`, `includes`, `module`, `plan` |
| `native/declarations.hpp.jinja` | `cpp` | One file per declaration | `abi`, `c_header`, `checked_types`, `dependencies`, `external`, `guard`, `includes`, `module`, `plan`, `statics` |
| `native/deprecations-pop.jinja` | `cpp` | Partial | None |
| `native/deprecations-push.jinja` | `cpp` | Partial | None |
| `native/cpp-async-bridge.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/cpp-async-method.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/cpp-async-static.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/enums.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/enums.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/forward.h.jinja` | `c`, `cpp`, `objc`, `kotlin`, `dart`, `wasm` | One file per declaration that shares the header of another one | `guard`, `target_header` |
| `native/keyed.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/keyed.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/layout-assertions.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/optional.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/optional.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/optional-constants.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/owned-record.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/owned-result.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/owned-values.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/record-conversion.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/record-list.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/record-list.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/record-list-types.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/recursive-records.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/result.h.jinja` | `c`, `cpp`, `swift`, `kotlin`, `dart` | Partial | The including template's variables |
| `native/result.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `native/stream.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/statics.cpp.jinja` | `cpp` | One file per module with static operations | `abi`, `c_header`, `checked_types`, `cpp_header`, `dependencies`, `external`, `plan`, `statics` |
| `native/integration.cmake.jinja` | `c`, `cpp`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per bundle that compiles native sources | `arc`, `binary`, `binary_source`, `components`, `include_dirs`, `module`, `sources` |
| `native/statics.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/sync-operation.h.jinja` | `c`, `cpp`, `swift`, `objc`, `kotlin`, `dart`, `wasm` | Partial | The including template's variables |
| `native/variant.h.jinja` | `c`, `cpp` | Partial | The including template's variables |
| `native/variant.hpp.jinja` | `cpp` | Partial | The including template's variables |
| `objc/array.h.jinja` | `objc` | One file per array type | `array`, `profile` |
| `objc/array.mm.jinja` | `objc` | One file per array type | `array`, `profile` |
| `objc/callback.h.jinja` | `objc` | One file per callback | `interface`, `profile` |
| `objc/callback.mm.jinja` | `objc` | One file per callback | `interface`, `profile` |
| `objc/constants.h.jinja` | `objc` | One file per module with public constants | `plan`, `profile` |
| `objc/constants.mm.jinja` | `objc` | One file per module with public constants | `plan`, `profile` |
| `objc/enum.h.jinja` | `objc` | One file per enum or flags type | `definition`, `profile` |
| `objc/interface-method.jinja` | `objc` | Partial | The including template's variables |
| `objc/interface.h.jinja` | `objc` | One file per interface | `interface`, `profile` |
| `objc/interface.mm.jinja` | `objc` | One file per interface | `interface`, `profile` |
| `objc/interfaces-private.h.jinja` | `objc` | One file per module | `plan`, `profile` |
| `objc/invoke.jinja` | `objc` | Partial | The including template's variables |
| `objc/module-private.h.jinja` | `objc` | One file per module | `plan`, `profile` |
| `objc/module.modulemap.jinja` | `objc` | One file per module | `plan`, `profile` |
| `objc/nominal-cast.jinja` | `objc` | Partial | The including template's variables |
| `objc/provider-entry.jinja` | `objc` | Partial | The including template's variables |
| `objc/record-method.jinja` | `objc` | Partial | The including template's variables |
| `objc/record-options.h.jinja` | `objc` | One file per record | `profile`, `record` |
| `objc/record-options.mm.jinja` | `objc` | One file per record | `profile`, `record` |
| `objc/record.h.jinja` | `objc` | One file per record | `profile`, `record` |
| `objc/record.mm.jinja` | `objc` | One file per record | `profile`, `record` |
| `objc/records-private.h.jinja` | `objc` | One file per module | `plan`, `profile` |
| `objc/result.h.jinja` | `objc` | One file per `Result` type | `profile`, `result` |
| `objc/result.mm.jinja` | `objc` | One file per `Result` type | `profile`, `result` |
| `objc/support-imports.jinja` | `objc` | Partial | The including template's variables |
| `objc/umbrella.h.jinja` | `objc` | One file per module | `plan`, `profile` |
| `objc/value-conversions.jinja` | `objc` | Partial | The including template's variables |
| `objc/variant-tag.h.jinja` | `objc` | One file per variant | `profile`, `variant` |
| `objc/variant.h.jinja` | `objc` | One file per variant | `profile`, `variant` |
| `objc/variant.mm.jinja` | `objc` | One file per variant | `profile`, `variant` |
| `python/api.py.jinja` | `python` | One file per module | `plan`, `profile` |
| `python/bindings.cpp.jinja` | `python` | One file per module | `plan`, `profile` |
| `python/bindings.py.jinja` | `python` | One file per module | `plan`, `profile` |
| `swift/arrays.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/async-consumer.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/async-provider.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/callback.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/bindings.swift.jinja` | `swift` | One file per module | `arena_values`, `constant_names`, `members`, `plan`, `swift_imports`, `swift_module`, `throwing_types`, `variant_cases` |
| `swift/constants.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/enums.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/implementations.c.jinja` | `swift` | One file per module that names Swift implementations | `interfaces`, `plan`, `swift_module` |
| `swift/implementations.swift.jinja` | `swift` | One file per module that names Swift implementations | `interfaces`, `plan`, `swift_module` |
| `swift/lists.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/module.modulemap.jinja` | `swift` | One file per module | `swift_module` |
| `swift/optional.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/package.swift.jinja` | `swift` | One file per module without Swift dependencies | `excluded`, `implementations`, `source`, `swift_module` |
| `swift/record-lists.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/results.swift.jinja` | `swift` | Partial | The including template's variables |
| `swift/variant.swift.jinja` | `swift` | Partial | The including template's variables |
| `tagged-word-codecs.cpp.jinja` | `kotlin`, `dart`, `wasm`, `python`, `csharp` | Partial | The including template's variables |
| `wasm/bindings.cpp.jinja` | `wasm` | One file per module | `plan`, `profile` |
| `wasm/bindings.d.mts.jinja` | `wasm`, or the `javascript` or `typescript` package | One file per module | `plan`, `profile` |
| `wasm/bindings.mjs.jinja` | `wasm`, or the `javascript` or `typescript` package | One file per module | `plan`, `profile` |
| `wasm/enums.d.mts.jinja` | `wasm` | Partial | The including template's variables |
| `wasm/enums.mjs.jinja` | `wasm` | Partial | The including template's variables |

## 🚀 Next Steps

- [Configuration](configuration.md)
- [Getting started](getting-started.md)
