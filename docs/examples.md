# 🗂️ Examples

This page lists every folder under [examples](../examples). Each example is a real module with an implementation and checks that CI generates, builds and runs. The Workflows column names the workflows in [.github/workflows](../.github/workflows) that run it, and [Test Matrix](test-matrix.md) shows where each workflow runs.

## 🗺️ Contents

- [🧱 One Project for Every Language](#-one-project-for-every-language)
- [🚀 Start Here](#-start-here)
- [📱 Apps and Hosts](#-apps-and-hosts)
- [🧩 One Example per Language](#-one-example-per-language)
- [🛠️ Real Tasks](#-real-tasks)
- [🔬 Features on the Native Targets](#-features-on-the-native-targets)
- [🤖 Kotlin and Android Modules](#-kotlin-and-android-modules)

## 🧱 One Project for Every Language

The file [examples/polyglue.yaml](../examples/polyglue.yaml) is a project YAML with the modules that all languages share: the accounts, the camera, the HTTP transport, the blocking HTTP client and the subscriptions. Each one has a single IDL and a single C++ implementation, and every language folder only calls it or implements its interfaces.

💻 **Shell · Generate One Shared Module for Swift**

```sh
uv run --locked polyglue support --config examples/polyglue.yaml
uv run --locked polyglue generate --config examples/polyglue.yaml --module camera --target swift
```

The first command writes the support folder, `examples/generated/support`, and the second one writes the code of the camera to `examples/camera/generated`. Without `--module`, it generates every shared module, each one in the `generated` folder beside its YAML file. All modules of the project name the same app binary, `samples`. An app that adds modules of its own, such as [examples/python](../examples/python), lists them together with the shared ones in its own project YAML.

## 🚀 Start Here

| Example | What it shows | Workflows |
| --- | --- | --- |
| [accounts](../examples/accounts) | A sign-in and a user repository written in C++, called from all ten languages, with async calls, results, two modules, configured file names and formatting, and calls from worker threads. Its [README](../examples/accounts/README.md) explains every check. | `c`, `csharp`, `cxx`, `dart`, `java`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [native](../examples/native) | A calculator in C++ called from C, Objective-C and Swift. | `c`, `compilers`, `cxx`, `kotlin`, `objective-c`, `oldest-ios`, `support`, `swift` |
| [greetings](../examples/greetings) | A greeter with listeners and records, implemented in C++ and in each managed language. | `cxx`, `dart`, `kotlin`, `objective-c`, `swift`, `wasm` |

## 📱 Apps and Hosts

| Example | What it shows | Workflows |
| --- | --- | --- |
| [android](../examples/android) | One Android app that runs the Kotlin checks of many modules on an emulator. | `kotlin` |
| [desugaring](../examples/desugaring) | Dates, times, timestamps and durations on Android API 21, from a prebuilt AAR in an app with core library desugaring and R8. | `kotlin` |
| [oldest-android](../examples/oldest-android) | C++ objects, a Kotlin listener, a Kotlin class the IDL names, an external type and an async call on Android API 21 without core library desugaring, also after R8. | `kotlin` |
| [booking](../examples/booking) | Kotlin and Java records that travel in an Android `Bundle` as `Parcelable` values, checked in the app of [desugaring](../examples/desugaring). | `kotlin` |
| [jvm](../examples/jvm) | Kotlin checks on the desktop JVM, built with Gradle. | `kotlin` |
| [apple](../examples/apple) | Swift and Objective-C checks for macOS, iOS, iPadOS, tvOS, watchOS, visionOS and Mac Catalyst, also on the oldest supported iOS. | `objective-c`, `oldest-ios`, `swift` |

## 🧩 One Example per Language

| Example | What it shows | Workflows |
| --- | --- | --- |
| [csharp](../examples/csharp) | The C# bindings: a ledger, rates, services, async calls, callbacks, streams and imports. | `csharp` |
| [dart](../examples/dart) | Dart Native checks for every feature, with isolates, calls that C++ makes into Dart inside other calls, and the fault sweep. | `dart`, `wasm` |
| [java](../examples/java) | The Java bindings on the desktop JVM with CheckJNI. | `java` |
| [python](../examples/python) | The Python bindings: services, async coroutines, streams and buffers. | `python-bindings` |
| [wasm](../examples/wasm) | JavaScript and TypeScript in Node and Chromium, and Dart Web. | `dart`, `wasm` |

## 🛠️ Real Tasks

| Example | What it shows | Workflows |
| --- | --- | --- |
| [audio](../examples/audio) | An audio player with a playback owner on macOS and iOS. | `kotlin`, `swift` |
| [camera](../examples/camera) | Camera frames converted to grayscale in C++ through shared buffers. | `csharp`, `cxx`, `dart`, `java`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [courier](../examples/courier) | Parcels passed between C++ and Dart through async operations and callbacks. | `dart` |
| [http](../examples/http) | An HTTP client in C++, a transport each language implements, and a blocking worker. | `csharp`, `cxx`, `dart`, `http-live`, `java`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [login](../examples/login) | A Dart sign-in that awaits a C++ service sending a real HTTP request. | `dart` |
| [mailbox](../examples/mailbox) | A C++ post office with async operations that calls Dart and Swift recipients. | `dart`, `swift` |
| [player](../examples/player) | A media player service with a recorder, set and used from every language. | `cxx`, `dart`, `kotlin`, `objective-c`, `swift`, `wasm` |
| [registry](../examples/registry) | Service slots shared by Swift and C++. | `kotlin`, `swift` |
| [subscriptions](../examples/subscriptions) | Battery and news subscriptions that a caller cancels, a level feed that waits for every listener and loses no level, a level meter that asks async callbacks, and constants grouped in interfaces. | `csharp`, `cxx`, `dart`, `java`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [templates](../examples/templates) | Custom templates that replace part of the generated code. | `c`, `cxx`, `dart`, `kotlin`, `objective-c`, `swift`, `wasm` |
| [nominal](../examples/nominal) | Configuration records with enums, flags and optional values. | `dart`, `kotlin`, `objective-c`, `swift`, `wasm` |

## 🔬 Features on the Native Targets

Each of these examples focuses on one feature and runs from C, C++ or both, and some also from other languages.

| Example | What it shows | Workflows |
| --- | --- | --- |
| [native-arrays](../examples/native-arrays) | Scalar arrays and lists. | `c`, `compilers`, `cxx`, `dart`, `kotlin`, `oldest-ios`, `support`, `swift` |
| [native-async](../examples/native-async) | Async operations in both directions, and a C++ task that cancels the call it waits for. | `c`, `compilers`, `cxx`, `dart`, `kotlin`, `oldest-ios`, `support`, `swift` |
| [native-async-interfaces](../examples/native-async-interfaces) | Interfaces with async operations passed as values. | `cxx` |
| [native-async-references](../examples/native-async-references) | Interface references through async operations. | `c`, `cxx`, `support` |
| [native-async-statics](../examples/native-async-statics) | `static` operations implemented in C++ and in C, async ones included, with text, numbers and records. | `cxx` |
| [native-async-streams](../examples/native-async-streams) | Streams returned by async operations. | `c`, `cxx`, `support` |
| [native-buffers](../examples/native-buffers) | Shared buffers. | `cxx`, `support` |
| [native-callbacks](../examples/native-callbacks) | Scoped, retained and async callbacks. | `cxx`, `support` |
| [native-constants](../examples/native-constants) | Public constants. | `c`, `cxx`, `dart`, `support` |
| [native-data-values](../examples/native-data-values) | `DataRef` values in records and results. | `c`, `cxx`, `support` |
| [native-equality](../examples/native-equality) | Structural equality of records and variants. | `cxx`, `swift`, `wasm` |
| [native-external-types](../examples/native-external-types) | Three external types, a point over a record, a distance over a number and a map marker that stays a live object: C++ host classes with adapters, called from C through their representations, and Kotlin, Java, Swift, Objective-C, Dart, Dart Web, JavaScript, Python and C# host types with their own adapters. | `c`, `csharp`, `dart`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [native-external-values](../examples/native-external-values) | External types in C++ inside callbacks, streams, records, variants and containers, also over text and a record that owns memory. | `cxx`, `support` |
| [native-faults](../examples/native-faults) | Allocation failures injected into the generated bridge of each language. | `csharp`, `cxx`, `dart`, `java`, `objective-c`, `python-bindings`, `support`, `swift`, `wasm` |
| [native-generics](../examples/native-generics) | Generic records and specialization aliases. | `c`, `cxx`, `support` |
| [native-inheritance](../examples/native-inheritance) | Single interface inheritance with base views. | `c`, `cxx`, `support` |
| [native-integration](../examples/native-integration) | The CMake functions of the support: a module added twice compiles once, and each wrong call stops with its own message. | `cxx` |
| [native-interfaces](../examples/native-interfaces) | Interface references as parameters and results. | `cxx`, `support` |
| [native-keyed](../examples/native-keyed) | Sets and maps. | `c`, `cxx`, `support` |
| [native-lists](../examples/native-lists) | Lists of scalars, text, records and optional values. | `c`, `compilers`, `cxx`, `oldest-ios`, `support`, `swift` |
| [native-modules](../examples/native-modules) | Modules that import each other. | `c`, `compilers`, `cxx` |
| [native-names](../examples/native-names) | Names chosen with `@c.name` and `@cpp.name`. | `c`, `cxx`, `support` |
| [native-nested](../examples/native-nested) | Nested lists. | `cxx`, `support` |
| [native-optional](../examples/native-optional) | Optional values and field defaults. | `c`, `cxx`, `dart`, `kotlin`, `oldest-ios`, `support`, `swift` |
| [native-overloads](../examples/native-overloads) | Overloaded operations. | `c`, `cxx`, `support` |
| [native-record-lists](../examples/native-record-lists) | Lists of records. | `cxx`, `support` |
| [native-recursive-records](../examples/native-recursive-records) | Records that hold lists of themselves. | `c`, `cxx` |
| [native-reference-values](../examples/native-reference-values) | Interface references inside records, optional values and results. | `c`, `cxx`, `support` |
| [native-registry](../examples/native-registry) | Service slots, and closing C and C++. | `cxx`, `support` |
| [native-result](../examples/native-result) | Typed results. | `c`, `compilers`, `cxx`, `dart`, `kotlin`, `oldest-ios`, `support`, `swift` |
| [native-result-parameters](../examples/native-result-parameters) | Results as parameters and record fields. | `c`, `cxx` |
| [native-stream-values](../examples/native-stream-values) | Streams of records. | `cxx`, `support` |
| [native-streams](../examples/native-streams) | Streams from synchronous operations. | `cxx`, `support` |
| [native-time](../examples/native-time) | Dates, times, timestamps and durations. | `cxx`, `support` |
| [native-uuid](../examples/native-uuid) | Uuid values and keys. | `c`, `cxx` |
| [native-value-constants](../examples/native-value-constants) | Constants of optional and bytes values. | `c`, `cxx` |
| [native-values](../examples/native-values) | Records, text and bytes. | `c`, `compilers`, `cxx`, `dart`, `kotlin`, `objective-c`, `support`, `swift`, `wasm` |
| [native-variants](../examples/native-variants) | Variants. | `cxx`, `support` |
| [native-weak-references](../examples/native-weak-references) | `WeakRef<T>` values. | `cxx`, `support` |

## 🤖 Kotlin and Android Modules

The [android](../examples/android) app builds these modules and runs their Kotlin checks on an emulator. The [jvm](../examples/jvm) project also runs `paired` and `shelter` on the desktop JVM.

| Example | What it shows |
| --- | --- |
| [collections](../examples/collections) | A catalog with lists, nested lists and Kotlin readers. |
| [inventory](../examples/inventory) | An inventory with sets, maps, overloads and a Kotlin auditor. |
| [linked-modules](../examples/linked-modules) | A kitchen module that imports a pantry module. |
| [meter](../examples/meter) | A meter with scoped and retained callbacks and a Kotlin watcher. |
| [paired](../examples/paired) | A cart whose module declares both Java and Kotlin, so both bindings run side by side. |
| [schedule](../examples/schedule) | A planner with variants, dates, times, timestamps, durations and uuid values. |
| [shelter](../examples/shelter) | An animal shelter with inheritance, callbacks, async operations, streams and maps. |
