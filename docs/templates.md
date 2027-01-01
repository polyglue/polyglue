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
        cpp/record.hpp.jinja: templates/special/header.jinja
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

Every language uses the same C++ files, so a template below `cpp/`, `bridge/`, `c-bridge/` or `wire/` belongs in `targets.cpp.templates`, whatever languages you generate. A template of a C header, such as `c/record.h.jinja`, belongs in `targets.c.templates`.

Includes and imports inside a template use the same lookup. So you can replace a single partial, such as `cpp/fields.jinja`, and every template that includes it uses your version.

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
| `c` | `c/...` | 1 |
| `cpp` | `cpp/...` | 1 |
| `bridge` | `bridge/...` | 2 |
| `c-bridge` | `c-bridge/...` | 2 |
| `wire` | `wire/...` | 2 |
| `swift` | `swift/...` | 3 |
| `objc` | `objc/...` | 4 |
| `java` | `java/...` | 4 |
| `jni` | `jni/...` | 2 |
| `kotlin` | `kotlin/...` | 5 |
| `dart` | `dart/...` | 4 |
| `csharp` | `csharp/...` | 4 |
| `wasm` | `wasm/...` | 3 |
| `python` | `python/...` | 3 |

A family's version changes when its variables, filters or macros change, or a generated header its templates include moves. A custom template without the line, or with another version, stops generation with `TEMPLATE_CONTRACT`. Update the template for the new model, then change its version line.

## 🎨 Wrap a Built-In Template

The `builtin/` prefix names the built-in template directly. Use it to add text around a template instead of copying it:

📄 **Jinja · Wrap a Built-in Template**

```jinja
{# polyglue render-model 1 #}
// Reviewed output of {{ plan.module | join(".") }}.
{% include "builtin/cpp/record.hpp.jinja" %}
```

The `builtin/` prefix works only while `inherit_builtin` is `true`.

The same works for partials: an override of a partial can `include`, `import` from or `extends` its built-in version. A template that reaches itself again through includes, imports or extends fails with `TEMPLATE_RECURSION`, and the message names every template in the cycle, such as `a.jinja -> b.jinja -> a.jinja`.

Each kind of declaration has a template of its own, so text you add to `cpp/record.hpp.jinja` appears in the header of every record and nowhere else.

[examples/templates](../examples/templates) wraps a template for C, C++, Swift, Objective-C, Kotlin, Dart and JS/TS this way. Each wrapper adds one constant that a small check program in that language reads, and CI compiles and runs every check.

| Target | Template ID | Check |
| --- | --- | --- |
| C | `c/record.h.jinja` | `c/stamps-check.c` |
| C++ | `cpp/record.hpp.jinja` | `stamps-check.cpp` |
| Swift | `swift/record.swift.jinja` | `swift/StampsCheck.swift` |
| Objective-C | `objc/record.h.jinja` | `objc/stamps-check.m` |
| Kotlin | `kotlin/record.kt.jinja` | `android/TemplateChecks.kt` |
| Dart | `dart/package.dart.jinja` | `dart/stamps_check.dart` |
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

Every template can use the helper `notes`, which renders for the language of the template.

- `notes.doc(key, indent)` returns the declaration's `///` documentation as that language's comment, or an empty string.
- `notes.deprecated(key, indent)` returns that language's deprecation attribute, or an empty string.
- `notes.deprecates` tells whether the module deprecates anything.
- `notes.available(type, indent)` returns the attribute with the Apple system versions a type or operation needs, on a line of its own, or an empty string. Only Swift and Objective-C templates use it.
- `notes.attribute(type)` returns the same Objective-C attribute for use inside a declaration.
- `notes.guard(container, type)` returns the system versions a Swift or Objective-C template checks before it uses a type that needs a newer system than the declaration around it.

A key is a C name: the C name of a record, enum, interface, callback or constant, or that name, a dot and the C name of a field, variant case, enum member or operation.

## 🎨 Template Catalog

The template ID is the template's path inside PolyGlue's `templates` folder. A partial is a template that other templates include or import. It renders with the variables of the template that includes it.

In Swift, Kotlin, Java, Dart and C#, the file of a type can have several parts: the type, and below it the code that connects it to native code. Each part has a template of its own, and PolyGlue writes the package, the namespace and the imports around them. So a custom template of a record changes the record and keeps the code below it.

Every template can also use these helpers:

- The globals `bundle`, `plan`, `namespace`, `cpp`, `c`, `literal`, `c_scalar`, `c_string` and `c_members`.
- The filter `camel`.
- In Swift, the filters `swift_id`, `swift_argument` and `swift_parameter`, and the globals `swift_parameters`, `swift_labels` and `reserved`. `names` spells the types of the file, and `literal` writes a value.
- In Objective-C, the globals `profile`, `plan`, `types`, `methods`, `literal` and `objc_parameters`, and `bridge` in the `bridge-` templates.
- In Kotlin, the filter `kotlin_name`. In Java and Kotlin, `file.name(...)` returns the short name of a class and adds its import.
- In the JNI templates, the globals `cpp`, `jni` and `profile`.
- In Dart, the filters `codec`, `initializer` and `parameter`.

| Template ID | Targets | Output | Render variables |
| --- | --- | --- | --- |
| `csharp/callback.cs.jinja` | `csharp` | One file per callback | `file`, `interface`, `profile` |
| `csharp/constants.cs.jinja` | `csharp` | One file when the module declares constants | `file`, `profile` |
| `csharp/enum.cs.jinja` | `csharp` | One file per enum or flags | `definition`, `file`, `profile` |
| `csharp/equality.jinja` | `csharp` | Partial | The arguments of its macros |
| `csharp/file.cs.jinja` | `csharp` | Every file, around the text of its own templates | `file`, `inside`, `sections` |
| `csharp/interface.cs.jinja` | `csharp` | One file per interface | `file`, `interface`, `profile` |
| `csharp/internal/callback.cs.jinja` | `csharp` | The second part of the file of each callback | `file`, `interface`, `profile` |
| `csharp/internal/external.cs.jinja` | `csharp` | A part of `csharp/internal/module.cs.jinja` for each external type the module describes | `externals`, `file`, `identity`, `profile`, `representation` |
| `csharp/internal/host.cs.jinja` | `csharp` | The last part of the file of each interface C# implements | `file`, `interface`, `profile` |
| `csharp/internal/module.cs.jinja` | `csharp` | One file per module | `externals`, `file`, `profile` |
| `csharp/internal/proxy.cs.jinja` | `csharp` | The second part of the file of each interface with operations | `file`, `interface`, `profile` |
| `csharp/internal/record.cs.jinja` | `csharp` | The second part of the file of each record | `file`, `profile`, `record` |
| `csharp/internal/variant.cs.jinja` | `csharp` | The second part of the file of each variant | `file`, `profile`, `record` |
| `csharp/record.cs.jinja` | `csharp` | One file per record | `file`, `profile`, `record` |
| `csharp/variant.cs.jinja` | `csharp` | One file per variant | `file`, `profile`, `record` |
| `dart/alias.dart.jinja` | `dart` | One file per second `specialize` name of a type | `alias`, `plan`, `profile` |
| `dart/callback.dart.jinja` | `dart` | One file per callback | `interface`, `plan`, `profile` |
| `dart/constants.dart.jinja` | `dart` | One file per module with public constants | `plan`, `profile` |
| `dart/enum.dart.jinja` | `dart` | One file per enum | `definition`, `plan`, `profile` |
| `dart/flags.dart.jinja` | `dart` | One file per flags type | `definition`, `plan`, `profile` |
| `dart/interface.dart.jinja` | `dart` | One file per interface | `interface`, `plan`, `profile` |
| `dart/internal/callback.dart.jinja` | `dart` | The second part of the file of each callback | `interface`, `plan`, `profile` |
| `dart/internal/enum.dart.jinja` | `dart` | The second part of the file of each enum | `definition`, `plan`, `profile` |
| `dart/internal/external.dart.jinja` | `dart` | A part of `dart/internal/module.dart.jinja` for each external type the module uses | `mapping`, `name`, `plan`, `profile`, `representation` |
| `dart/internal/interface.dart.jinja` | `dart` | The second part of the file of each interface with operations | `interface`, `plan`, `profile` |
| `dart/internal/module.dart.jinja` | `dart` | One file per module with operations or external types | `bundle`, `externals`, `linked`, `offered`, `plan`, `profile` |
| `dart/internal/record.dart.jinja` | `dart` | The second part of the file of each record | `plan`, `profile`, `record` |
| `dart/internal/variant.dart.jinja` | `dart` | The second part of the file of each variant | `plan`, `profile`, `record` |
| `dart/package.dart.jinja` | `dart` | One file per module, the package entry | `exports`, `plan`, `profile` |
| `dart/pubspec.yaml.jinja` | `dart` | One file per module | `plan`, `profile` |
| `dart/record.dart.jinja` | `dart` | One file per record | `plan`, `profile`, `record` |
| `dart/variant.dart.jinja` | `dart` | One file per variant | `plan`, `profile`, `record` |
| `java/callback-proxy.java.jinja` | `java` | The second part of the file of each callback | `file`, `interface`, `profile` |
| `java/callback.java.jinja` | `java` | One file per callback | `file`, `interface`, `profile` |
| `java/constants.java.jinja` | `java` | One file per module with constants | `constants`, `file`, `name`, `profile` |
| `java/conversion.java.jinja` | `java` | One file per external type that an adapter converts | `file`, `mapping`, `name`, `profile`, `representation` |
| `java/enum.java.jinja` | `java` | One file per enum | `definition`, `file`, `profile` |
| `java/file.java.jinja` | `java` | Every file, around the text of its own templates | `body`, `file` |
| `java/flags.java.jinja` | `java` | One file per flags type | `definition`, `file`, `profile` |
| `java/implementation.java.jinja` | `java` | The last part of the file of each interface whose class the IDL names | `file`, `interface`, `profile` |
| `java/interface.java.jinja` | `java` | One file per interface | `file`, `interface`, `profile` |
| `java/proxy.java.jinja` | `java` | The second part of the file of each interface with instances | `file`, `interface`, `profile` |
| `java/record.java.jinja` | `java` | One file per record and per generic record | `content`, `file`, `key`, `name`, `parameters`, `profile`, `record` |
| `java/values.jinja` | `java` | Partial | The arguments of its macros |
| `java/variant.java.jinja` | `java` | One file per variant | `file`, `profile`, `variant` |
| `jni/callback.cpp.jinja` | `java`, `kotlin` | One file per callback | `includes`, `interface`, `named`, `path` |
| `jni/callback.hpp.jinja` | `java`, `kotlin` | A part of `bridge/types.hpp.jinja` for each callback | `interface`, `named` |
| `jni/enum.hpp.jinja` | `java`, `kotlin` | A part of `bridge/types.hpp.jinja` for each enum or flags type | `definition`, `named`, `shared` |
| `jni/external.hpp.jinja` | `java`, `kotlin` | A part of `bridge/types.hpp.jinja` for each external type that an adapter converts | `identity`, `representation` |
| `jni/file.jinja` | `java`, `kotlin` | Partial | The arguments of its macros |
| `jni/function.jinja` | `java`, `kotlin` | Partial | The arguments of its macros |
| `jni/interface.cpp.jinja` | `java`, `kotlin` | One file per interface | `includes`, `interface`, `named`, `path` |
| `jni/parcel.cpp.jinja` | `java`, `kotlin` | One file per record or variant with `parcelable` | `includes`, `path`, `record` |
| `jni/record.hpp.jinja` | `java`, `kotlin` | A part of `bridge/types.hpp.jinja` for each record, variant or generic record | `records`, `shared` |
| `kotlin/alias.kt.jinja` | `kotlin` | One file per `specialize` name | `alias`, `file`, `profile` |
| `kotlin/callback-proxy.kt.jinja` | `kotlin` | The second part of the file of each callback | `file`, `interface`, `profile` |
| `kotlin/callback.kt.jinja` | `kotlin` | One file per callback | `file`, `interface`, `profile` |
| `kotlin/constants.kt.jinja` | `kotlin` | One file per module with constants | `constants`, `file`, `profile` |
| `kotlin/conversion.kt.jinja` | `kotlin` | One file per external type that an adapter converts | `file`, `mapping`, `name`, `profile`, `representation` |
| `kotlin/enum.kt.jinja` | `kotlin` | One file per enum | `definition`, `file`, `profile` |
| `kotlin/file.kt.jinja` | `kotlin` | Every file, around the text of its own templates | `body`, `file` |
| `kotlin/flags.kt.jinja` | `kotlin` | One file per flags type | `definition`, `file`, `profile` |
| `kotlin/implementation.kt.jinja` | `kotlin` | The last part of the file of each interface whose class the IDL names | `file`, `interface`, `profile` |
| `kotlin/interface.kt.jinja` | `kotlin` | One file per interface | `file`, `interface`, `profile` |
| `kotlin/proxy.kt.jinja` | `kotlin` | The second part of the file of each interface with instances | `file`, `interface`, `profile` |
| `kotlin/record.kt.jinja` | `kotlin` | One file per record and per generic record | `content`, `file`, `key`, `name`, `parameters`, `profile`, `record` |
| `kotlin/values.jinja` | `kotlin` | Partial | The arguments of its macros |
| `kotlin/variant.kt.jinja` | `kotlin` | One file per variant | `file`, `profile`, `variant` |
| `bridge/enum.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | A part of `bridge/types.hpp.jinja` for each enum | `definition` |
| `bridge/external.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | A part of `bridge/types.hpp.jinja` for each external type | `mapping`, `representation` |
| `bridge/generic.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | A part of `bridge/types.hpp.jinja` for each generic record | `generic` |
| `bridge/interface.cpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per interface | `header`, `interface` |
| `bridge/interface.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per interface | `interface` |
| `bridge/record.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | A part of `bridge/types.hpp.jinja` for each record | `record` |
| `bridge/types.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per module in the bridge of each language | `forwards`, `includes`, `parts` |
| `c/alias.h.jinja` | `c`, `swift` | One file per specialization alias | `alias` |
| `c/callback.h.jinja` | `c`, `swift` | One file per callback | `interface` |
| `c/constant.jinja` | `c`, `swift` | Partial | The including template's variables |
| `c/constants.h.jinja` | `c`, `swift` | One file per module with public constants | `constants` |
| `c/enum.h.jinja` | `c`, `swift` | One file per enum or flags type | `definition` |
| `c/file.jinja` | `c`, `swift` | Partial | The including template's variables |
| `c/function.jinja` | `c`, `swift` | Partial | The including template's variables |
| `c/interface.h.jinja` | `c`, `swift` | One file per interface | `interface` |
| `c/record.h.jinja` | `c`, `swift` | One file per record | `record` |
| `c/variant.h.jinja` | `c`, `swift` | One file per variant | `record` |
| `c-bridge/callback.cpp.jinja` | `c`, `swift` | One file per callback | `includes`, `interface`, `path` |
| `c-bridge/function.jinja` | `c`, `swift` | Partial | The including template's variables |
| `c-bridge/interface.cpp.jinja` | `c`, `swift` | One file per interface | `includes`, `interface`, `path` |
| `c-bridge/record.hpp.jinja` | `c`, `swift` | A part of `bridge/types.hpp.jinja` for each record | `record` |
| `c-bridge/variant.hpp.jinja` | `c`, `swift` | A part of `bridge/types.hpp.jinja` for each variant | `record` |
| `cpp/alias.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per specialization alias | `alias`, `scope` |
| `cpp/callback.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per callback | `interface`, `scope` |
| `cpp/constant.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | Partial | The including template's variables |
| `cpp/constants.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per module with public constants | `plan`, `scope` |
| `cpp/enum.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per enum | `definition`, `scope` |
| `cpp/fields.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | Partial | The including template's variables |
| `cpp/file.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | Partial | The including template's variables |
| `cpp/flags.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per flags type | `definition`, `scope` |
| `cpp/generic.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per generic record | `generic`, `scope` |
| `cpp/interface.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per interface | `interface`, `scope` |
| `cpp/record.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per record | `record`, `scope` |
| `cpp/variant.hpp.jinja` | `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `wasm`, `python`, `csharp` | One file per variant | `record`, `scope` |
| `wire/callback.cpp.jinja` | `dart`, `wasm`, `csharp` | One file per callback | `host`, `includes`, `interface` |
| `wire/interface.cpp.jinja` | `dart`, `wasm`, `csharp` | One file per interface | `host`, `includes`, `interface` |
| `wire/module.cpp.jinja` | `dart`, `wasm`, `csharp` | One file per module | `bundle`, `plan` |
| `objc/bridge-callback.hpp.jinja` | `objc` | A part of `objc/types.hpp.jinja` for each callback | `interface`, `named` |
| `objc/bridge-external.hpp.jinja` | `objc` | A part of `objc/types.hpp.jinja` for each external type that an adapter converts | `identity`, `mapping`, `representation` |
| `objc/bridge-interface.mm.jinja` | `objc` | One file per interface with operations | `header`, `includes`, `interface`, `named` |
| `objc/bridge-record.hpp.jinja` | `objc` | A part of `objc/types.hpp.jinja` for each record | `named`, `record` |
| `objc/bridge-record.mm.jinja` | `objc` | One file per record | `header`, `named`, `record` |
| `objc/bridge-variant.hpp.jinja` | `objc` | A part of `objc/types.hpp.jinja` for each variant | `named`, `record` |
| `objc/bridge-variant.mm.jinja` | `objc` | One file per variant | `header`, `named`, `record` |
| `objc/callback.h.jinja` | `objc` | One file per callback | `declaration`, `interface`, `scope` |
| `objc/constant.jinja` | `objc` | Partial | The arguments of its macros |
| `objc/constants.h.jinja` | `objc` | One file per module with public constants | `scope` |
| `objc/constants.mm.jinja` | `objc` | One file per module or constant group with constants that are objects | `constants`, `header` |
| `objc/enum.h.jinja` | `objc` | One file per enum or flags type | `definition` |
| `objc/equality.jinja` | `objc` | Partial | The arguments of its macros |
| `objc/file.jinja` | `objc` | Partial | The arguments of its macros |
| `objc/initializer.jinja` | `objc` | Partial | The arguments of its macros |
| `objc/interface.h.jinja` | `objc` | One file per interface | `declaration`, `interface`, `scope` |
| `objc/module.modulemap.jinja` | `objc` | One file per module | `headers` |
| `objc/record.h.jinja` | `objc` | One file per record | `defaults`, `record`, `required`, `scope` |
| `objc/scope.jinja` | `objc` | Partial | The arguments of its macros |
| `objc/types.hpp.jinja` | `objc` | One file per module with values | `forwards`, `headers`, `includes`, `parts` |
| `objc/variant.h.jinja` | `objc` | One file per variant | `defaults`, `record`, `required`, `scope`, `variant` |
| `python/alias.py.jinja` | `python` | One file per specialization alias | `item`, `key`, `name`, `names`, `profile` |
| `python/callback.py.jinja` | `python` | One file per callback | `item`, `key`, `name`, `names`, `profile` |
| `python/constants.py.jinja` | `python` | One file per module with public constants | `constants`, `names`, `profile` |
| `python/enum.py.jinja` | `python` | One file per enum or flags | `item`, `key`, `name`, `names`, `profile` |
| `python/interface.py.jinja` | `python` | One file per interface | `item`, `key`, `name`, `names`, `profile` |
| `python/internal/callback.hpp.jinja` | `python` | A part of `bridge/types.hpp.jinja` for each callback | `interface`, `native`, `profile`, `typed` |
| `python/internal/enum.hpp.jinja` | `python` | A part of `bridge/types.hpp.jinja` for each enum or flags | `definition`, `native`, `profile` |
| `python/internal/external.hpp.jinja` | `python` | A part of `bridge/types.hpp.jinja` for each external type with a Python adapter | `identity`, `mapping`, `native`, `representation` |
| `python/internal/generic.hpp.jinja` | `python` | A part of `bridge/types.hpp.jinja` for each generic record | `generic`, `native`, `profile` |
| `python/internal/interface.cpp.jinja` | `python` | One file per interface | `includes`, `interface`, `native`, `profile`, `typed` |
| `python/internal/module.cpp.jinja` | `python` | One file per module | `bundle`, `profile` |
| `python/internal/record.hpp.jinja` | `python` | A part of `bridge/types.hpp.jinja` for each record | `native`, `profile`, `record`, `typed`, `types` |
| `python/internal/variant.hpp.jinja` | `python` | A part of `bridge/types.hpp.jinja` for each variant | `native`, `profile`, `record`, `typed`, `types` |
| `python/native.py.jinja` | `python` | One file per module with interfaces | `contract`, `linked`, `profile` |
| `python/record.py.jinja` | `python` | One file per record or generic record | `item`, `key`, `name`, `names`, `profile` |
| `python/variant.py.jinja` | `python` | One file per variant | `item`, `key`, `name`, `names`, `profile` |
| `swift/alias.swift.jinja` | `swift` | One file per second `specialize` name of a type | `alias`, `literal`, `names`, `plan` |
| `swift/answer.jinja` | `swift` | Partial | The arguments of its macros |
| `swift/bridge-callback.swift.jinja` | `swift` | The second part of the file of each callback | `interface`, `literal`, `names`, `plan` |
| `swift/bridge-extended.swift.jinja` | `swift` | One file per interface of another module that this module extends | `descendants`, `interface`, `literal`, `module`, `names`, `plan` |
| `swift/bridge-external.swift.jinja` | `swift` | One file per external type that an adapter converts | `literal`, `mapping`, `name`, `names`, `plan`, `representation` |
| `swift/bridge-interface.swift.jinja` | `swift` | The second part of the file of each interface with operations | `descendants`, `interface`, `literal`, `methods`, `names`, `own`, `plan`, `table` |
| `swift/bridge-record.swift.jinja` | `swift` | The second part of the file of each record | `conformances`, `literal`, `measured`, `names`, `plan`, `record`, `type_name` |
| `swift/bridge-variant.swift.jinja` | `swift` | The second part of the file of each variant | `conformances`, `literal`, `measured`, `names`, `plan`, `record`, `type_name` |
| `swift/call.jinja` | `swift` | Partial | The arguments of its macros |
| `swift/callback.swift.jinja` | `swift` | One file per callback | `interface`, `literal`, `names`, `plan` |
| `swift/constants.swift.jinja` | `swift` | One file per module with public constants | `literal`, `names`, `plan` |
| `swift/derived.jinja` | `swift` | Partial | The including template's variables |
| `swift/enum.swift.jinja` | `swift` | One file per enum | `conformances`, `definition`, `literal`, `names`, `plan` |
| `swift/flags.swift.jinja` | `swift` | One file per flags type | `conformances`, `definition`, `literal`, `names`, `plan` |
| `swift/implementations.c.jinja` | `swift` | One file per module that names Swift implementations | `interfaces`, `module`, `plan` |
| `swift/implementations.swift.jinja` | `swift` | One file per module that names Swift implementations | `interfaces`, `module`, `plan` |
| `swift/imports.jinja` | `swift` | The start of every file | `imports` |
| `swift/interface.swift.jinja` | `swift` | One file per interface | `descendants`, `interface`, `literal`, `methods`, `names`, `own`, `plan`, `table` |
| `swift/module.c.jinja` | `swift` | One file per module | None |
| `swift/module.modulemap.jinja` | `swift` | One file per module | `folder`, `module` |
| `swift/record.swift.jinja` | `swift` | One file per record | `conformances`, `literal`, `measured`, `names`, `plan`, `record`, `type_name` |
| `swift/signature.jinja` | `swift` | Partial | The arguments of its macros |
| `swift/variant.swift.jinja` | `swift` | One file per variant | `conformances`, `literal`, `measured`, `names`, `plan`, `record`, `type_name` |
| `wasm/bindings.d.mts.jinja` | `wasm` | One file per module | `plan`, `profile` |
| `wasm/bindings.mjs.jinja` | `wasm` | One file per module | `plan`, `profile` |

The templates of `c/` and `c-bridge/` also render for every other target when an interface of the module has the marker `+c`.

## 🚀 Next Steps

- [Configuration](configuration.md)
- [Getting started](getting-started.md)
