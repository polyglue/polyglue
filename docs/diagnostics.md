# 🩺 Diagnostics

Every problem PolyGlue reports has a stable code. The command line prints `file:line:column: CODE: message` on standard error. An error stops the command, and a warning does not: it prints `file:line:column: warning: CODE: message` and the command goes on. Pass `--warnings-as-errors` to `analyze-sources`, `validate` or `generate` to stop at a warning too, before any file is written. With `--json`, it prints one JSON object per line with these keys: `code`, `severity`, `message`, `guidance`, `module`, `target`, `span` and `related`. `module` and `target` are `null` when the problem is not tied to one generation job.

| Code | Severity | Meaning | What to do |
| --- | --- | --- | --- |
| `AMBIGUOUS_IMPORT` | error | An import with an alias names both a module and a declaration. | Rename the module or the declaration, or import the declaration without an alias. |
| `AMBIGUOUS_REFERENCE` | error | A type name matches declarations from several modules. | Qualify the name with its module or alias. |
| `AMBIGUOUS_VALUE_REFERENCE` | error | A value reference matches several declarations. | Qualify the constant or enum member with its type or module. |
| `ANNOTATION_ARGUMENTS` | error | An annotation has missing, extra or invalid arguments. | Pass the arguments the annotation catalog documents. |
| `ANNOTATION_DUPLICATE` | error | An annotation is repeated on one declaration. | Keep one copy of the annotation. |
| `ANNOTATION_PLACEMENT` | error | An annotation is placed on a declaration it does not apply to. | Move the annotation to a supported declaration or remove it. |
| `ANNOTATION_UNKNOWN` | error | An annotation is not in the catalog. | Check the spelling against the IDL feature guide. |
| `CONFIG_DEPENDENCY_VERSION` | error | A dependency module has a different version than the one required. | Update the dependency version or the module it points to. |
| `CONFIG_DUPLICATE_KEY` | error | A YAML mapping repeats a key. | Keep one entry for the key. |
| `CONFIG_ENCODING` | error | The configuration is not valid UTF-8 text. | Save the YAML file as UTF-8 without control characters or half surrogate pairs. |
| `CONFIG_LIMIT` | error | The configuration exceeds a fixed size, nesting or module limit. | Reduce the configuration file or split the project. |
| `CONFIG_MODULE_CONFLICT` | error | Two configuration files declare the same module. | Give each module YAML a unique module name. |
| `CONFIG_PATH` | error | A configured path is missing, outside the module directory or of the wrong kind. | Use an existing relative path inside the module directory. |
| `CONFIG_READ` | error | The configuration file cannot be read. | Check that the path names a readable regular file. |
| `CONFIG_SYNTAX` | error | The configuration is not valid in the supported YAML subset. | Fix the YAML at the reported location. |
| `CONFIG_TYPE` | error | A setting has the wrong value type. | Use the type the configuration reference lists for the key. |
| `CONFIG_UNKNOWN_KEY` | error | A configuration key is unknown or not supported here. | Remove the key or check its spelling against the configuration reference. |
| `CONFIG_VALUE` | error | A setting has a value that is not allowed. | Use one of the values the configuration reference lists for the key. |
| `CONSTANT_CYCLE` | error | Constants refer to each other in a cycle. | Break the cycle by giving one constant a literal value. |
| `CSHARP_BRIDGE_LIMIT` | error | A value crossing the C# bridge has more than 256 scalar fields. | Split the record or pass part of it separately. |
| `CSHARP_EXTERNAL_TYPE` | error | The `csharp` mapping of an external type does not give full dotted C# names. | Write the namespace in `type`, such as `App.Maps.GeoPoint`, and remove `imports`. |
| `CSHARP_NAME_COLLISION` | error | A generated C# name collides with another type, member or namespace. | Rename the declaration, give it an explicit target name or set targets.csharp.namespace. |
| `DART_BRIDGE_LIMIT` | error | A value crossing the Dart bridge has more than 256 scalar fields. | Split the record or pass part of it separately. |
| `DART_NAME_COLLISION` | error | A generated Dart name collides or is reserved. | Rename the declaration or give it a name with @dart.name. |
| `DART_SUPPORT` | error | The Dart dependencies of a module use different support packages. | Generate the modules from one project file, which gives them one Dart support package. |
| `DECLARATION_LIMIT` | error | The sources declare more symbols than the limit allows. | Split the module or raise the documented limit. |
| `DEPENDENCY_CYCLE` | error | Modules depend on each other in a cycle. | Move the shared declarations into a module both can import. |
| `DUPLICATE_COLLECTION_KEY` | error | A set or map literal repeats a key. | Remove the repeated key. |
| `DUPLICATE_ENUM_VALUE` | error | Two enum or flags members have the same value. | Give each member a distinct value. |
| `DUPLICATE_IMPLEMENTATION` | error | An interface repeats an implementation marker. | List each implementing language once. |
| `DUPLICATE_MEMBER` | error | A declaration repeats a member name. | Rename one of the members. |
| `DUPLICATE_OPERATION` | error | Two operations have the same name and argument types. | Change the name or the argument types of one operation. |
| `DUPLICATE_SYMBOL` | error | A module declares the same name twice. | Rename one of the declarations. |
| `EMPTY_INTERFACE` | error | An interface declares no operations and inherits none. | Add an operation or inherit from a base interface. |
| `EXTERNAL_TYPE_DUPLICATE` | error | An external type has the name of another external type or declaration of its module. | Rename the external type in its descriptor. |
| `EXTERNAL_TYPE_REPRESENTATION` | error | The representation of an external type is missing or of the wrong kind. | Name a scalar, or a value type or interface of the same module as module.Name. |
| `EXTERNAL_TYPE_TARGET` | error | An external type has no mapping for a target that is generated. | Add a mapping for the target to the descriptor, or expose the representation there. |
| `FLOAT_RANGE` | error | A floating point literal is outside the range of its type. | Use a value the target type can represent. |
| `FLUTTER_SUPPORT` | error | The Flutter plugins of an app cannot share one support plugin. | Generate the modules from one project file, which gives them one support plugin. |
| `FORMATTER_FAILED` | error | The configured formatter failed or timed out on the staged output. | Fix the formatter options or raise targets.<target>.formatter.timeout. Nothing was published. |
| `FORMATTER_MISSING` | error | The configured formatter cannot be found or started. | Install the formatter or fix targets.<target>.formatter.command. |
| `FORMATTING_SOURCE` | error | A rendered source cannot be read, so its layout cannot change. | Correct the custom template that renders the source, or remove the formatting option. |
| `GENERIC_OWNER` | error | No single module owns a concrete generic record. | Write one `specialize` in a module that every use depends on. |
| `GENERIC_PARAMETER_CONFLICT` | error | A generic parameter name conflicts with another name. | Rename the generic parameter. |
| `IDL_LITERAL_OR_LIMIT` | error | An IDL string is not valid Unicode or the source nests too deeply. | Fix the string or reduce the nesting at the reported location. |
| `IDL_SYNTAX` | error | The IDL source does not follow the grammar. | Fix the syntax at the reported location. |
| `IMPLEMENTATION_CONFLICT` | error | An interface names implementations in two languages that share one host. | Keep one of the two `@<language>.implementation` annotations. |
| `IMPLEMENTATION_LANGUAGE` | error | An interface names an implementation in a language its markers exclude. | Add the language's marker to the interface or remove the annotation. |
| `IMPLEMENTATION_LIBRARY` | error | An interface names a JavaScript or Dart implementation, or an external type has a Dart adapter, and the module YAML does not name the library or app package that defines it. | Set `targets.wasm.implementations` or `targets.dart.implementations`. |
| `IMPORT_CONFLICT` | error | An import conflicts with a local declaration or another import. | Use an alias for the import. |
| `INHERITANCE_CYCLE` | error | Interfaces inherit from each other in a cycle. | Remove one of the base declarations. |
| `INHERITED_OPERATION_CONFLICT` | error | A derived interface redeclares an inherited operation differently. | Match the inherited signature or rename the operation. |
| `INTEGER_RANGE` | error | An integer literal is outside the range of its type. | Use a value the target type can represent. |
| `INVALID_ARRAY_ELEMENT` | error | An array uses an element type arrays do not support. | Use a scalar element type or a list. |
| `INVALID_BASE_TYPE` | error | A base declaration is not an interface. | Inherit only from interfaces. |
| `INVALID_KEY_TYPE` | error | A set or map uses a key type that is not allowed. | Use a scalar, string, enum or uuid key. |
| `INVALID_LITERAL_TYPE` | error | A literal does not match the declared type, or the type has no literal form. | Write a literal of the declared type. Types such as uuid and records accept only `null` in an optional value. |
| `INVALID_STATIC_BASE` | error | An interface with only static operations is used as a base. | Inherit from an interface with instance operations. |
| `INVALID_STATIC_VALUE` | error | An interface with only static operations is used as a value. | Pass an interface with instance operations. |
| `INVALID_TEMPORAL_LITERAL` | error | The text of a date, timestamp or duration literal is malformed or outside its range. | Write a date such as `2026-12-24`, a UTC time such as `2026-12-24T09:30:00Z` or a duration such as `PT1H30M`. |
| `INVALID_TYPE_REFERENCE` | error | A type reference names something that is not a type. | Reference a record, enum, flags, variant, interface or callback. |
| `INVALID_VALUE_POSITION` | error | A type is used where values of it cannot appear. | Move the type to a supported position. |
| `INVALID_VALUE_REFERENCE` | error | A value reference names something that is not a value. | Reference a constant or an enum member. |
| `INVALID_WEAK_TARGET` | error | A weak reference points at a type that cannot be weak. | Use WeakRef only with interfaces. |
| `JAVA_NAME_COLLISION` | error | A generated Java name collides or is a Java keyword. | Rename the declaration or give it a name with @java.name. |
| `JVM_PACKAGE_CONFLICT` | error | Java and Kotlin bindings of one module would declare classes in the same package. | Leave targets.kotlin.package out to use the Java package plus .kotlin, or give it another package. |
| `KOTLIN_BRIDGE_LIMIT` | error | A value crossing the Kotlin bridge has more than 256 scalar fields. | Split the record or pass part of it separately. |
| `KOTLIN_NAME_COLLISION` | error | Two generated Kotlin names collide. | Rename one declaration or give it an explicit target name. |
| `KOTLIN_PARAMETER_LIMIT` | error | An operation has more parameters than the Kotlin bridge allows. | Group parameters into a record. |
| `KOTLIN_SDK_FLOOR` | error | Dates, timestamps or durations need a higher Android API level. | Set targets.kotlin.min_sdk to 26 or higher, where java.time is available. |
| `MODULE_ALIAS_REQUIRED` | error | A module import needs an alias. | Add `as Alias` to the import. |
| `MODULE_NOT_SYMBOL` | error | A module name is used where a declaration is expected. | Import or reference a declaration inside the module. |
| `MODULE_REQUIRED` | error | The command needs a single module. | Use a module YAML or choose one module. |
| `NATIVE_EMPTY` | error | A declaration lowers to an empty native type. | Add at least one field or member. |
| `NATIVE_IMPORT` | error | An imported module cannot be lowered for the target. | Declare the same target in the imported module. |
| `NATIVE_NAME` | error | A name is not valid in the target language. | Rename the declaration or give it an explicit target name. |
| `NATIVE_NAME_COLLISION` | error | Two generated native names collide. | Rename one declaration or give it an explicit target name. |
| `NATIVE_UNSUPPORTED` | error | A construct is not generated for the selected target yet. | Use a supported construct or another target, as the message says. |
| `OBJC_NAME_COLLISION` | error | Two generated Objective-C names collide. | Rename one declaration or set a different Objective-C prefix. |
| `OBJC_SELECTOR` | error | An Objective-C selector does not match its method. | Give @objc.selector one keyword for every parameter, including the result, error and completion parameters. |
| `OUTPUT_BUSY` | error | Another generation holds the output lock. | Wait for the other run to finish, then generate again. |
| `OUTPUT_INVENTORY` | error | The planned or recorded output inventory is invalid. | Rename declarations whose file names clash by case, are too long or use a reserved name, or remove a damaged output directory and generate again. |
| `OUTPUT_MODIFIED` | error | A generated file was edited after generation. | Revert the edit or pass --overwrite-owned. |
| `OUTPUT_PATH` | error | The output path is unsafe, or two bundles share a folder. | Give every target of every module its own folder, without symlinks or traversal. |
| `OUTPUT_RETIRED` | error | The build would still compile a generated file the IDL no longer produces. | Run generate again with --cleanup-retired. Move your changes out of an edited file and delete it. |
| `OUTPUT_UNOWNED` | error | The output directory holds files PolyGlue did not generate. | Choose an empty or PolyGlue-owned output directory. |
| `OUTPUT_WRITE` | error | Writing the generated output failed. | Check permissions and free space, then generate again. |
| `PLATFORM_AVAILABILITY` | error | A declaration claims wider Apple availability than the declarations it uses. | Raise the declaration's minimum version or omit the platform to take the needed one. |
| `PRIVATE_SIGNATURE_TYPE` | error | A public declaration exposes a private type. | Make the type public or keep the declaration private. |
| `PRIVATE_SYMBOL` | error | An import names a private declaration of another module. | Make the declaration public or stop importing it. |
| `PYTHON_EXTERNAL_IMPORT` | error | The `python` mapping of an external type does not name its host type and adapter as members of one Python module each. | Name a class in `type` and one importable module in `imports`. |
| `PYTHON_NAME_COLLISION` | error | A generated Python name is a keyword or collides with another name. | Rename the declaration or give it an explicit @python.name. |
| `RECURSIVE_VALUE_LAYOUT` | error | Records contain each other by value in a cycle. | Break the cycle with an optional, list or interface reference. |
| `REFERENCE_TYPE_MISMATCH` | error | A reference type does not match its declared position. | Use the reference type the position requires. |
| `SOURCE_ENCODING` | error | An IDL file is not valid UTF-8. | Save the IDL file as UTF-8. |
| `SOURCE_FILE_LIMIT` | error | An IDL file exceeds the byte limit. | Split the file or raise the documented limit. |
| `SOURCE_OWNER_CONFLICT` | error | An IDL file belongs to several modules. | List each IDL file in exactly one module. |
| `SOURCE_PATH` | error | An IDL path of the module YAML is missing or is not an IDL file. | Name an existing file that ends in .idl, relative to the module YAML. |
| `SOURCE_PATTERN` | error | A source pattern is invalid or matches nothing. | Fix the pattern in `sources` or `excludes`. |
| `SOURCE_READ` | error | An IDL file cannot be read. | Check that the file exists and is readable. |
| `SOURCE_TOTAL_LIMIT` | error | The IDL sources exceed the total byte limit. | Split the module or raise the documented limit. |
| `SPECIALIZATION_CYCLE` | error | Generic specializations refer to each other in a cycle. | Break the cycle between the specializations. |
| `SPECIALIZATION_LIMIT` | error | Generic specializations exceed the depth or count limit. | Reduce the nesting of generic instances. |
| `STATIC_WITHOUT_NATIVE` | error | A static operation is declared on an interface not implemented in C or C++. | Add `+cpp` or `+c` to the interface or remove the static operation. |
| `SUPPORT_RESOURCES` | error | The packaged support sources are missing or unreadable. | Reinstall PolyGlue. |
| `SWIFT_NAME` | error | A Swift name or argument label is not valid. | Write @swift.name as a Swift name such as index(of:in:) with one label per parameter, and use @swift.label or the labels of @swift.name, not both. |
| `SWIFT_NAME_COLLISION` | error | Two generated Swift names collide. | Rename one declaration or give it an explicit target name. |
| `TARGET_REQUIRED` | error | The command needs a target. | Pass --target or declare targets in the module YAML. |
| `TARGET_UNSUPPORTED` | error | The target is not a built-in target. | Use one of the targets the configuration reference lists. |
| `TEMPLATE_CONTRACT` | error | A custom template does not declare the render-model version of its family. | Start the template with {# polyglue render-model N #} using the version in docs/templates.md, and update it for that model. |
| `TEMPLATE_MISSING` | error | A required template was not found. | Provide the template or keep inherit_builtin enabled. |
| `TEMPLATE_PATH` | error | A template file resolves outside its directory or cannot be read. | Keep readable template files inside the configured directory. |
| `TEMPLATE_RECURSION` | error | A template reaches itself through includes, imports or extends. | Break the cycle the message names. |
| `TEMPLATE_RENDER` | error | A template failed while rendering. | Fix the template, usually an undefined variable or an operation on the wrong type. |
| `TEMPLATE_SYNTAX` | error | A template is not valid Jinja2 or UTF-8. | Fix the template at the reported line. |
| `TYPE_ARITY` | error | A type has the wrong number of type arguments. | Pass the number of type arguments the type declares. |
| `TYPE_LIMIT` | error | A type nests too many levels or names too many types. | Move a part of the type into a record of its own. |
| `UNDECLARED_DEPENDENCY` | error | An import names a module that is not a declared dependency. | Add the module to `dependencies`. |
| `UNKNOWN_ENUM_MEMBER` | error | An enum member reference names no member. | Check the member name. |
| `UNKNOWN_FLAG_BITS` | error | A flags value sets bits no member declares. | Use only declared flags members. |
| `UNKNOWN_IMPLEMENTATION` | error | An interface names an unknown implementation language. | Use +c, +cpp, +swift, +objc, +kotlin, +java, +dart, +js, +python or +csharp. |
| `UNKNOWN_MODULE` | error | A module name is not known. | Check the module name and the dependencies. |
| `UNKNOWN_SYMBOL` | error | A name refers to no declaration. | Check the spelling and the imports. |
| `UNUSED_IMPORT` | warning | A file imports a name it never uses. | Remove the import. |
| `WASM_BRIDGE_LIMIT` | error | A value crossing the WASM bridge has more than 256 scalar fields. | Split the record or pass part of it separately. |
| `WASM_EXTERNAL_IMPORT` | error | The `wasm` mapping of an external type does not name its host type and adapter as exports of one ES module each. | Name an exported identifier in `type` and one ES module in `imports`. |
| `WASM_NAME_COLLISION` | error | Two generated JS names collide. | Rename one declaration or give it an explicit target name. |
