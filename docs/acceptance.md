# 🔄 Cross-Language Acceptance

Every language calls an implementation written in another language, and every language implements an interface that another language calls. This page lists each direction with the example that proves it and the command that runs it.

CI runs every row on each push. To repeat a row on your machine, run the commands of the listed workflow step from the repository root, on a host with the same toolchain. Each step generates fresh bindings, builds the native code and runs the check, so a clean checkout is enough.

## 🔄 Directions

| Caller | Implementation | Example | Workflow and step |
| --- | --- | --- | --- |
| Flutter on Android | Kotlin | [examples/flutter/audio](../examples/flutter/audio) | `flutter.yml`, Android, Tests |
| Flutter on iOS and macOS | Swift | [examples/flutter/audio](../examples/flutter/audio) | `flutter.yml`, iOS and macOS, Tests |
| Flutter Web in Chromium | C++ compiled to WASM, and C++ calling Dart back | [examples/flutter/journal](../examples/flutter/journal) | `flutter.yml`, Web, Tests |
| Dart | C++ | [examples/greetings](../examples/greetings) | `dart.yml`, Direct calls |
| C++ | Dart (provider and callback) | [examples/courier](../examples/courier) | `dart.yml`, Async providers and callbacks |
| Kotlin on the JVM | C++ | [examples/jvm](../examples/jvm) | `kotlin.yml`, Desktop JVM |
| Kotlin on Android | C++, and C++ calling Kotlin back | [examples/greetings](../examples/greetings) | `kotlin.yml`, Android, Execute Kotlin and C++ interop with CheckJNI |
| Java | C++, and C++ calling Java back | [examples/java](../examples/java) | `java.yml`, Execute Java and C++ interop on the JVM with CheckJNI |
| Swift | C++, and C++ calling Swift back | [examples/greetings](../examples/greetings) | `swift.yml`, Direct calls |
| Objective-C | C++, and C++ calling Objective-C back | [examples/greetings](../examples/greetings) | `objective-c.yml`, Direct calls |
| Python | C++, and C++ calling Python back | [examples/python](../examples/python) | `python-bindings.yml`, Build the extension and run the Python consumer and providers against C++ |
| C# | C++, and C++ calling C# back | [examples/csharp](../examples/csharp) | `csharp.yml`, Generate, build and run the C# ledger checks |
| JavaScript in Node and Chromium | C++ compiled to WASM, and C++ calling JavaScript back | [examples/wasm/greetings](../examples/wasm/greetings) | `wasm.yml`, Direct calls |
| C | C++ | [examples/native](../examples/native) | `c.yml` |
| C++ | C | [examples/native](../examples/native) | `cxx.yml`, Generate and execute the calculator |
| C, HTTP client with a local fixture server | C++ over nonblocking sockets | [examples/http](../examples/http) | `cxx.yml`, HTTP client |
| C, camera frames | C++ grayscale | [examples/camera](../examples/camera) | `cxx.yml`, Camera grayscale fixtures |

## 🧩 Switching the Implementation Never Changes the Caller

A caller holds a reference to an interface, not to the language behind it. These checks change the implementation while the caller keeps the same code and the same reference:

- The Flutter audio test sets a `PlaybackOwner` from C++, then from Kotlin or Swift, then from Dart. One Dart reference, taken before the first set, reaches each layer in turn. Clearing the Dart layer leaves the slot empty, so only an explicit set restores a layer.
- The Flutter Web journal app sets one `PageOwner` from C++, then from a JavaScript module of the page, then from Dart, and checks the same order of replacement and clearing in Chromium (`flutter.yml`, Web).
- The WASM service check lets JavaScript and C++ take turns setting the same service, and every caller reaches the latest one (`wasm.yml`, Media player service).
- The greetings examples pass a listener written in the calling language to the same C++ `Greeter` that every other language calls.
