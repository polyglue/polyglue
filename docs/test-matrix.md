# 🧪 Test Matrix

This page lists what CI runs, on which hosts, and what kind of evidence each run gives. Every workflow checks out the commit, installs the locked generator, writes the support folder and fresh bindings, builds them with the real toolchain and runs the checks. A build that compiles proves only that it compiles, so the tables keep build-only results apart from runs.

## 🏷️ Kinds of Evidence

| Kind | What it proves |
| --- | --- |
| Host | The check ran on the CI machine itself: Linux, macOS or Windows. |
| Simulator | The check ran inside an Apple simulator that CI booted, such as an iPhone or Apple TV simulator. |
| Emulator | The check ran inside an Android emulator that CI booted. |
| Browser | The check ran inside a real browser, headless Chromium. |
| Build-only | The code compiled, but nothing ran, such as the code blocks of the guides or the checks for the oldest Apple systems. |

Every job that a push starts uploads an evidence record with `tools/ci-evidence.py`. It names the commit, the kinds of evidence, the tool versions, the sanitizers, the conformance cases that passed and the copy counts of the shared buffers. The report below reads the records of one commit with the `gh` command, lists each kind apart and fails when a workflow did not pass or a job left no record.

🛠️ **Terminal · Report the Evidence of a Commit**

```bash
uv run --locked python tools/evidence-report.py --revision "$(git rev-parse HEAD)"
```

## 🔁 Workflows That Run on a Push

A push that changes only Markdown files, `docs/` or `extras/` has `[skip ci]` in its commit subject and starts no workflow. A pull request with only such changes starts none either. Any other change starts all of them. The evidence report needs a commit that ran them.

Linux runs every example of a language. Another system repeats only what can behave differently there, such as threads, library loading and the main check of each language. The pairs of `interop.yml` pass every kind of value on every system.

| Workflow | Hosts | Evidence | What it runs |
| --- | --- | --- | --- |
| `python.yml` | Linux | Host | The generator tests on the oldest and the newest supported CPython, with exact 100% statement and branch coverage on the newest, and a wheel installed from the source distribution. |
| `docs.yml` | Linux, macOS | Host, Build-only | Links, anchors, code fences and the documented commands of every Markdown page. The code blocks of every page compile against bindings generated from the IDL of the page: Swift and Objective-C on macOS, every other language on Linux. |
| `c.yml` | Linux, Windows | Host | Every C example, including async operations, streams, modules and the accounts fixture, each generated header compiled on its own, and two libraries that share one core or keep separate ones. Windows links the runtime as a DLL. |
| `cxx.yml` | Linux | Host | Every C++ example, each generated header compiled on its own, the CMake functions of the support, the signature inventory, the HTTP and camera fixtures and allocation failures injected into the generated bridge. |
| `compilers.yml` | Linux, Windows | Host | The main C and C++ examples with Clang and MSVC. `c.yml` and `cxx.yml` build them with GCC. |
| `swift.yml` | macOS | Host, Build-only | Every Swift example, strict concurrency checks, the signature inventory, the fault sweep, and a build for the oldest system of every Apple platform. |
| `objective-c.yml` | macOS | Host, Simulator, Build-only | Every Objective-C example, each generated header compiled on its own, its Swift import names, the signature inventory, the fault sweep, checks on an iOS simulator and a build for the oldest system of every Apple platform. |
| `kotlin.yml` | Linux, Windows, Android | Host, Emulator, Build-only | Kotlin on the desktop JVM with CheckJNI. The Linux job adds the accounts fixture, the Kotlin and Java external type adapters and the signature inventory. Kotlin runs on an Android emulator with CheckJNI, and the oldest supported Android, API 21, runs dates and times with core library desugaring, `Parcelable` records and an app without desugaring on 32-bit x86. That app also builds for `armeabi-v7a`. |
| `java.yml` | Linux, Windows | Host | Java on the desktop JVM with CheckJNI and the fault sweep. The Linux job adds the accounts fixture, the HTTP fixtures and the signature inventory. |
| `interop.yml` | Linux, Windows, macOS | Host | C, C++, Java, Kotlin, Python, C#, Dart and, on macOS, Objective-C and Swift in one Dart process, which also runs the JVM with CheckJNI, CPython and .NET. A Flutter desktop app runs the same pairs with Flutter as one more language, and Dart in isolates of its own. Each language calls every other one with numbers, text, bytes, dates, times, identifiers, enums, flags, collections, records, variants, constants, generic records, optional values, results, interfaces, callbacks, async operations, streams, buffers, service slots, external types and the types of other modules, and the last job fails when one result is missing. |
| `interop.yml` | Android | Emulator | C, C++, Java, Kotlin, Dart and Flutter in one Flutter app, with CheckJNI. Each language calls every other one with the same cases. |
| `interop.yml` | iOS, tvOS, watchOS, visionOS, Mac Catalyst | Simulator, Host | C, C++, Objective-C and Swift in one process, and Dart and Flutter too on iOS, where a Flutter app runs them. Each language calls every other one with the same cases. Mac Catalyst runs on the host. |
| `interop.yml` | Linux | Host, Browser | C, C++, JavaScript and TypeScript in one WebAssembly instance, in Node and in headless Chromium, where a Dart program and a Flutter app join them. Each language calls every other one with the same cases. WebAssembly has one thread, so the case that calls a callback from another thread does not exist there. JavaScript starts the other hosts, so it stays attached in these pairs, and `wasm.yml` checks its own close. |
| `dart.yml` | Linux, macOS, Windows | Host | Every Dart Native example on Linux. macOS and Windows run the examples that depend on the system, such as isolates and blocking calls, and Windows adds more of them, such as HTTP, linked modules and the fault sweep. Each check runs under a time limit. When one hangs, Linux and macOS also print its native stacks, except in the HTTP transport and the blocking worker. The Linux job also analyzes modules that use every type and every app type alone in every position, and compares the signature inventory. |
| `wasm.yml` | Linux | Host, Browser | JavaScript and TypeScript in Node and headless Chromium, strict TypeScript checks, the signature inventory, Dart Web and the native test of C++ tasks. |
| `python-bindings.yml` | Linux, Windows | Host | The Python bindings and the fault sweep on the oldest and the newest supported CPython on Linux and on the newest one on Windows. The Linux jobs add the accounts fixture, the external types and the signature inventory, and the newest one checks the types of the generated code, the support and two callers. |
| `csharp.yml` | Linux, Windows | Host | The C# bindings on .NET and the fault sweep. The Linux job adds the HTTP fixtures, the accounts fixture, the external types and the signature inventory. |
| `support.yml` | Linux, macOS, Windows | Host | The native tests of the support library on every platform, and on macOS also with AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer. On Linux, generated examples that start threads run with ThreadSanitizer, and others run with AddressSanitizer, LeakSanitizer and UndefinedBehaviorSanitizer, as most examples of `cxx.yml` do. Seeded faults prove that the sanitizers catch them. A short fuzz run and a bridge baseline follow. The native tests and most generated C++ examples also run as 32-bit x86, and the native tests and the examples that depend on the processor as 32-bit ARM under the QEMU processor emulator. Windows and macOS also share one core between two libraries, keep separate cores apart and unload a library early. |

## ▶️ Workflows You Start by Hand

| Workflow | What it runs |
| --- | --- |
| `publish.yml` | Requires a passed result of every job on the commit, then uploads the package the Python workflow tested to PyPI. |
| `fuzz.yml` | Fuzzes each ABI converter for the number of seconds you choose. |
| `oldest-ios.yml` | Builds the C, C++, Objective-C and Swift checks for iOS 15.0 and runs them on an iOS 15.5 simulator, which it downloads from Apple. |
| `http-live.yml` | Sends one request to a public HTTP service. Every other HTTP check uses a local server, so CI never depends on the network. |

## 🧩 Fixtures Every Language Runs

Some fixtures run in every language, or in every language that can run them, so a difference between languages shows up as a failed check:

| Fixture | Languages | Where |
| --- | --- | --- |
| Accounts: sign-in and a user repository | C, C++, C#, Dart, Java, JavaScript, Kotlin, Objective-C, Python, Swift | [examples/accounts](../examples/accounts) |
| Camera frames and grayscale | C, C#, Dart, Java, JavaScript, Kotlin, Objective-C, Python, Swift | [examples/camera](../examples/camera) |
| Allocation failures in the generated bridge | C++, C#, Dart, Java, JavaScript, Objective-C, Python, Swift | [examples/native-faults](../examples/native-faults) |

## 🚧 What CI Does Not Cover

- No check needs a physical device. Apple and Android checks run on simulators and emulators.
- A build-only result compiled but did not run. The evidence record of its job names that kind.
- The fuzz, live HTTP and oldest iOS workflows run only when you start them.
- The oldest macOS, tvOS, watchOS, visionOS and Mac Catalyst versions are proven by compilation only. The compiler rejects every API that is newer than the target, but no hosted machine runs those systems.
- No Android app runs on 32-bit ARM, because the runner has no emulator for it. Its library builds for `armeabi-v7a`, and the same C++ code runs as 32-bit ARM on Linux.
- Android XR does not run in CI. Its emulator needs a hardware GPU with Vulkan, and the hosted Linux runners have none. The Android checks of `kotlin.yml` and the Android pairs of `interop.yml` ran by hand on the Android XR emulator of a Mac with Apple silicon, so an update of PolyGlue is not checked there automatically.
