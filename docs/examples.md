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

The file [examples/polyglue.yaml](../examples/polyglue.yaml) is a project YAML with the modules that all languages share: the accounts, the camera, the HTTP client and the subscriptions. Each one has a single IDL and a single C++ implementation, and every language folder only calls it or implements its interfaces.

💻 **Shell · Generate One Shared Module for Swift**

```sh
uv run --locked polyglue generate --config examples/polyglue.yaml --module camera --target swift --output build/camera-swift
```

Without `--module`, the command generates every shared module beside its YAML file. All modules of the project name the same app binary, `samples_native`. An app that adds modules of its own, such as [examples/python](../examples/python), lists them together with the shared ones in its own project YAML.

## 🚀 Start Here

| Example | What it shows | Workflows |
| --- | --- | --- |
| [accounts](../examples/accounts) | A sign-in and a user repository written in C++, called from all ten languages, with async calls, results, two modules, configured file names and formatting, and calls from worker threads. Its [README](../examples/accounts/README.md) explains every check. | `c`, `cxx`, `csharp`, `dart`, `java`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [native](../examples/native) | A calculator in C++ called from C, Objective-C and Swift. | `c`, `cxx`, `objective-c`, `swift` |
| [greetings](../examples/greetings) | A greeter with listeners and records, implemented in C++ and in each managed language. | `cxx`, `dart`, `objective-c`, `swift`, `wasm` |

## 📱 Apps and Hosts

| Example | What it shows | Workflows |
| --- | --- | --- |
| [android](../examples/android) | One Android app that runs the Kotlin checks of many modules on an emulator. | `kotlin` |
| [jvm](../examples/jvm) | Kotlin checks on the desktop JVM, built with Gradle. | `kotlin` |
| [apple](../examples/apple) | Swift and Objective-C checks for macOS, iOS, iPadOS, tvOS, watchOS, visionOS and Mac Catalyst, also on the oldest supported iOS. | `apple`, `objective-c`, `oldest-ios`, `swift` |
| [flutter](../examples/flutter) | Flutter apps for Android, iOS, macOS, Linux, Windows and the web. | `flutter` |

## 🧩 One Example per Language

| Example | What it shows | Workflows |
| --- | --- | --- |
| [csharp](../examples/csharp) | The C# bindings: a ledger, rates, services, async calls, callbacks, streams and imports. | `csharp` |
| [dart](../examples/dart) | Dart Native checks for every feature, with isolates, calls that C++ makes into Dart inside other calls, and the fault sweep. | `dart`, `wasm` |
| [java](../examples/java) | The Java bindings on the desktop JVM with CheckJNI. | `java` |
| [python](../examples/python) | The Python bindings: services, async coroutines, streams and buffers. | `python-bindings` |
| [wasm](../examples/wasm) | JavaScript and TypeScript in Node and Chromium, and Dart Web. | `dart`, `flutter`, `wasm` |

## 🛠️ Real Tasks

| Example | What it shows | Workflows |
| --- | --- | --- |
| [audio](../examples/audio) | An audio player with a playback owner on macOS and iOS. | `swift` |
| [camera](../examples/camera) | Camera frames converted to grayscale in C++ through shared buffers. | `cxx`, `dart`, `java`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [courier](../examples/courier) | Parcels passed between C++ and Dart through async operations and callbacks. | `dart` |
| [http](../examples/http) | An HTTP client in C++, a transport each language implements, and a blocking worker. | `csharp`, `cxx`, `dart`, `http-live`, `java`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [login](../examples/login) | A Dart sign-in that awaits a C++ service sending a real HTTP request. | `dart` |
| [mailbox](../examples/mailbox) | A C++ post office with async operations that calls Dart and Swift recipients. | `dart`, `swift` |
| [player](../examples/player) | A media player service with a recorder, set and used from every language. | `cxx`, `dart`, `objective-c`, `swift`, `wasm` |
| [registry](../examples/registry) | Service slots shared by Swift and C++. | `swift` |
| [subscriptions](../examples/subscriptions) | Battery and news subscriptions that a caller cancels. | `cxx`, `dart`, `java`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [templates](../examples/templates) | Custom templates that replace part of the generated code. | `c`, `cxx`, `dart`, `objective-c`, `swift`, `wasm` |
| [nominal](../examples/nominal) | Configuration records with enums, flags and optional values. | `dart`, `objective-c`, `swift`, `wasm` |

## 🔬 Features on the Native Targets

Each of these examples focuses on one feature and runs from C, C++ or both, and some also from other languages.

| Example | What it shows | Workflows |
| --- | --- | --- |
| [native-arrays](../examples/native-arrays) | Scalar arrays and lists. | `c`, `cxx`, `dart` |
| [native-async](../examples/native-async) | Async operations in both directions. | `c`, `cxx`, `dart` |
| [native-async-interfaces](../examples/native-async-interfaces) | Interfaces with async operations passed as values. | `cxx` |
| [native-async-references](../examples/native-async-references) | Interface references through async operations. | `c`, `cxx` |
| [native-async-statics](../examples/native-async-statics) | Async `static` operations with text, numbers and records. | `cxx` |
| [native-async-streams](../examples/native-async-streams) | Streams returned by async operations. | `c`, `cxx` |
| [native-buffers](../examples/native-buffers) | Shared buffers. | `cxx` |
| [native-callbacks](../examples/native-callbacks) | Scoped, retained and one-shot callbacks. | `cxx` |
| [native-cancellation](../examples/native-cancellation) | `CancellationToken` parameters. | `c`, `cxx` |
| [native-constants](../examples/native-constants) | Public constants. | `c`, `cxx`, `dart` |
| [native-data-values](../examples/native-data-values) | `DataRef` values in records and results. | `c`, `cxx` |
| [native-equality](../examples/native-equality) | Structural equality of records and variants. | `cxx`, `swift`, `wasm` |
| [native-external-types](../examples/native-external-types) | Three external types, a point over a record, a distance over a number and a map marker that stays a live object: C++ host classes with adapters, called from C through their representations, and Kotlin, Java, Swift, Objective-C, Dart, Dart Web, JavaScript, Python and C# host types with their own adapters. | `c`, `csharp`, `dart`, `kotlin`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [native-external-values](../examples/native-external-values) | External types in C++ inside callbacks, streams, records, variants and containers, also over text and a record that owns memory. | `cxx`, `support` |
| [native-faults](../examples/native-faults) | Allocation failures injected into the generated glue of each language. | `csharp`, `cxx`, `dart`, `java`, `objective-c`, `python-bindings`, `swift`, `wasm` |
| [native-generics](../examples/native-generics) | Generic records and specialization aliases. | `c`, `cxx` |
| [native-inheritance](../examples/native-inheritance) | Single interface inheritance with base views. | `c`, `cxx` |
| [native-integration](../examples/native-integration) | The generated integration file, and one CMake file that builds nine languages and takes the ones that fit each platform. | `cxx`, `kotlin`, `objective-c`, `wasm` |
| [native-interfaces](../examples/native-interfaces) | Interface references as parameters and results. | `cxx` |
| [native-keyed](../examples/native-keyed) | Sets and maps. | `c`, `cxx` |
| [native-lists](../examples/native-lists) | Lists of scalars, text, records and optional values. | `c`, `cxx` |
| [native-modules](../examples/native-modules) | Modules that import each other. | `c`, `compilers`, `cxx` |
| [native-names](../examples/native-names) | Names chosen with `@c.name` and `@cpp.name`. | `c`, `cxx` |
| [native-nested](../examples/native-nested) | Nested lists. | `cxx` |
| [native-optional](../examples/native-optional) | Optional values and field defaults. | `c`, `cxx`, `dart`, `swift` |
| [native-overloads](../examples/native-overloads) | Overloaded operations. | `c`, `cxx` |
| [native-record-lists](../examples/native-record-lists) | Lists of records. | `cxx` |
| [native-recursive-records](../examples/native-recursive-records) | Records that hold lists of themselves. | `c`, `cxx` |
| [native-reference-values](../examples/native-reference-values) | Interface references inside records, optional values and results. | `c`, `cxx` |
| [native-registry](../examples/native-registry) | Service slots and change observers. | `cxx` |
| [native-result](../examples/native-result) | Typed results. | `c`, `cxx`, `dart` |
| [native-result-parameters](../examples/native-result-parameters) | Results as parameters and record fields. | `c`, `cxx` |
| [native-stream-values](../examples/native-stream-values) | Streams of records. | `cxx` |
| [native-streams](../examples/native-streams) | Streams from synchronous operations. | `cxx` |
| [native-time](../examples/native-time) | Dates, timestamps and durations. | `cxx` |
| [native-uuid](../examples/native-uuid) | Uuid values and keys. | `c`, `cxx` |
| [native-value-constants](../examples/native-value-constants) | Constants of optional and bytes values. | `c`, `cxx` |
| [native-values](../examples/native-values) | Records, text and bytes. | `c`, `cxx`, `dart`, `objective-c`, `swift`, `wasm` |
| [native-variants](../examples/native-variants) | Variants. | `cxx` |
| [native-weak-references](../examples/native-weak-references) | `WeakRef<T>` values. | `cxx` |

## 🤖 Kotlin and Android Modules

The [android](../examples/android) app builds these modules and runs their Kotlin checks on an emulator. The [jvm](../examples/jvm) project also runs `paired` and `shelter` on the desktop JVM.

| Example | What it shows |
| --- | --- |
| [collections](../examples/collections) | A catalog with lists, nested lists and Kotlin readers. |
| [inventory](../examples/inventory) | An inventory with sets, maps, overloads and a Kotlin auditor. |
| [linked-modules](../examples/linked-modules) | A kitchen module that imports a pantry module. |
| [meter](../examples/meter) | A meter with scoped, retained and one-shot callbacks and a Kotlin watcher. |
| [paired](../examples/paired) | A cart whose module declares both Java and Kotlin, so both bindings run side by side. |
| [schedule](../examples/schedule) | A planner with variants, dates, timestamps, durations and uuid values. |
| [shelter](../examples/shelter) | An animal shelter with inheritance, callbacks, async operations, streams and maps. |
