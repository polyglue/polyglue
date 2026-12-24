# 🏷️ Annotations

This page lists every annotation the IDL accepts: where it goes, what it takes and what it changes. Write each annotation on its own line above the declaration, field, operation or parameter it applies to.

📄 **IDL · Annotate a Repository**

```idl
@deprecated("Use AccountRepository instead")
interface UserRepository +cpp {
    static shared(): UserRepository;

    @c.name("remove")
    @cpp.name("remove")
    async delete(id: int64): bool;

    watch(@ownership("retained") changed: Changed): void;
}
```

## 🗺️ Contents

- [🌍 Annotations for Every Language](#-annotations-for-every-language)
- [✏️ Names for One Language](#-names-for-one-language)
- [🪄 Implementations for One Language](#-implementations-for-one-language)
- [🍎 Apple Annotations](#-apple-annotations)
- [🚧 Annotations Generation Rejects](#-annotations-generation-rejects)
- [🚨 Mistakes PolyGlue Reports](#-mistakes-polyglue-reports)

## 🌍 Annotations for Every Language

| Annotation | Where it goes | What it does |
| --- | --- | --- |
| `@deprecated("message")` | Records, variants, interfaces, enums, flags, callbacks and constants | Marks the declaration deprecated in every language with the message. See [Documentation and Deprecation](idl-feature-guide.md#-documentation-and-deprecation). |
| `@ownership("scoped")`, `@ownership("retained")`, `@ownership("one-shot")` | Callback parameters | Sets how long the receiver may keep the callback. `scoped` is the default. See [Callbacks](idl-feature-guide.md#-callbacks) and [Memory and Ownership](memory.md#-callbacks). |

## ✏️ Names for One Language

`@<language>.name("Name")` gives a declaration, field, operation, parameter, enum member or variant case another name in one language. The languages are `c`, `cpp`, `swift`, `objc`, `kotlin`, `java`, `dart`, `javascript`, `typescript`, `python` and `csharp`. `javascript` and `typescript` must agree.

| Annotation | What it changes |
| --- | --- |
| `@c.name` | The C name. Every target builds on the C header, so it also changes the C symbols behind every other language. |
| `@cpp.name` | The C++ name only. |
| Any other `@<language>.name` | The name in that one language. |

A name that is a keyword in a language, such as `delete` in C and C++, needs a name annotation for that language. [Custom Names](idl-feature-guide.md#-custom-names) shows every language, and [Troubleshooting](troubleshooting.md#-a-name-is-a-keyword-in-c-or-c) shows the keyword case.

## 🪄 Implementations for One Language

`@<language>.implementation("Class")` on an interface names the class that implements it in one language. The first call through the empty service slot creates that class once. The languages are `kotlin`, `java`, `swift`, `objc`, `dart`, `javascript`, `python` and `csharp`. [Create a Service on First Use](idl-feature-guide.md#-create-a-service-on-first-use) shows every language.

## 🍎 Apple Annotations

| Annotation | Where it goes | What it does |
| --- | --- | --- |
| `@platform.apple(ios: "17.0", macos: "14.0")` | Types and operations | Sets the minimum Apple system versions in Swift and Objective-C. The keys are `ios`, `macos`, `tvos`, `watchos`, `visionos` and `catalyst`. See [Apple Availability](languages/swift.md#-apple-availability). |
| `@swift.label("to")` | Parameters | Sets the Swift argument label of one parameter. `_` removes it. See [Custom Names in Swift](languages/swift.md#-custom-names). |
| `@swift.main_actor` | Interfaces with `@swift.implementation` | Creates the named Swift class on the main actor. See [Create on the Main Actor](languages/swift.md#-create-on-the-main-actor). |
| `@objc.selector("load:completion:")` | Operations | Sets the whole Objective-C selector, including the error and completion parts. See [Names in Objective-C](languages/objective-c.md#-names). |

## 🚧 Annotations Generation Rejects

The IDL checks `@thread("main")` on interfaces, operations and callbacks, but no target generates it yet. Swift generates `@swift.main_actor` only on an interface that also has `@swift.implementation`, and not on operations or other interfaces. A module that uses `@thread("main")` fails generation with `NATIVE_UNSUPPORTED` on every target, and one that uses `@swift.main_actor` elsewhere fails Swift generation with it, so the annotation is never ignored in silence.

## 🚨 Mistakes PolyGlue Reports

| Code | Cause |
| --- | --- |
| `ANNOTATION_UNKNOWN` | The annotation is not on this page. |
| `ANNOTATION_PLACEMENT` | The annotation is on a declaration it does not apply to, such as `@ownership` on a field. |
| `ANNOTATION_ARGUMENTS` | An argument is missing, extra or not allowed, such as `@ownership("forever")`. |
| `ANNOTATION_DUPLICATE` | The same annotation appears twice on one declaration. |

[Diagnostics](diagnostics.md) lists every code.
