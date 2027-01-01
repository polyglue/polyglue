# 🔄 Cross-Language Acceptance

Every language calls an implementation written in another language, and every language implements an interface that another language calls. This page lists each direction with the example that proves it and the command that runs it.

CI runs every row on each push that changes more than documentation. To repeat a row on your machine, run the commands of the listed workflow step from the repository root, on a host with the same toolchain. Most steps write the support folder and fresh bindings, build the native code and run the check, so a clean checkout is enough. The camera step needs `uv run --locked polyglue support --config examples/polyglue.yaml` first, and the Android step needs the APKs of the step before it.

## 🔄 Directions

| Caller | Implementation | Example | Workflow and step |
| --- | --- | --- | --- |
| Dart | C++ | [examples/greetings](../examples/greetings) | `dart.yml`, Direct calls |
| C++ | Dart (provider and callback) | [examples/courier](../examples/courier) | `dart.yml`, Async providers and callbacks |
| Kotlin on the JVM | C++ | [examples/jvm](../examples/jvm) | `kotlin.yml`, Desktop JVM, Execute Kotlin and C++ interop on the JVM with CheckJNI |
| Kotlin on Android | C++, and C++ calling Kotlin back | [examples/greetings](../examples/greetings) | `kotlin.yml`, Android, Execute Kotlin and C++ interop with CheckJNI |
| Java | C++, and C++ calling Java back | [examples/java](../examples/java) | `java.yml`, Execute Java and C++ interop on the JVM with CheckJNI |
| Swift | C++, and C++ calling Swift back | [examples/greetings](../examples/greetings) | `swift.yml`, Direct calls |
| Objective-C | C++, and C++ calling Objective-C back | [examples/greetings](../examples/greetings) | `objective-c.yml`, Direct calls |
| Python | C++, and C++ calling Python back | [examples/python](../examples/python) | `python-bindings.yml`, Build the app binary and run the Python consumer and providers against C++ |
| C# | C++, and C++ calling C# back | [examples/csharp](../examples/csharp) | `csharp.yml`, Generate, build and run the C# ledger checks |
| JavaScript in Node and Chromium | C++ compiled to WASM, and C++ calling JavaScript back | [examples/wasm/greetings](../examples/wasm/greetings) | `wasm.yml`, Direct calls |
| C | C++ | [examples/native](../examples/native) | `c.yml` |
| C++ | C | [examples/native](../examples/native) | `cxx.yml`, Generate and execute the calculator |
| C, HTTP client with a local fixture server | C++ over nonblocking sockets | [examples/http](../examples/http) | `cxx.yml`, HTTP client |
| C, camera frames | C++ grayscale | [examples/camera](../examples/camera) | `cxx.yml`, Camera grayscale fixtures |

## 🧩 Switching the Implementation Never Changes the Caller

A caller holds a reference to an interface, not to the language behind it. These checks change the implementation while the caller keeps the same code and the same reference:

- The WASM service check lets JavaScript and C++ take turns setting the same service, and every caller reaches the latest one (`wasm.yml`, Media player service).
- The greetings examples pass a listener written in the calling language to the same C++ `Greeter` that every other language calls.
