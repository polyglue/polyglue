# 🧪 Test Matrix

This page lists what CI runs, on which hosts, and what kind of evidence each run gives. Every workflow checks out the commit, installs the locked generator, generates fresh bindings, builds them with the real toolchain and runs the checks. A build that compiles proves only that it compiles, so the tables keep build-only results apart from runs.

## 🏷️ Kinds of Evidence

| Kind | What it proves |
| --- | --- |
| Host | The check ran on the CI machine itself: Linux, macOS or Windows. |
| Simulator | The check ran inside an Apple simulator that CI booted, such as an iPhone or Apple TV simulator. |
| Emulator | The check ran inside an Android emulator that CI booted. |
| Browser | The check ran inside a real browser, headless Chromium. |
| Build-only | The code compiled and linked, but nothing ran. CI reports this when a platform has no simulator runtime on the host. |

Every job uploads an evidence record with `tools/ci-evidence.py`. It names the commit, the kinds of evidence, the tool versions, the sanitizers, the conformance cases that passed and the copy counts of the shared buffers. The report below reads the records of one commit with the `gh` command, lists each kind apart and fails when a workflow did not pass or a job left no record.

🛠️ **Terminal · Report the Evidence of a Commit**

```bash
uv run --locked python tools/evidence-report.py --revision "$(git rev-parse HEAD)"
```

## 🔁 Workflows That Run on Every Push

| Workflow | Hosts | Evidence | What it runs |
| --- | --- | --- | --- |
| `python.yml` | Linux | Host | The generator tests with exact 100% statement and branch coverage on every supported CPython, and a wheel installed from the source distribution. |
| `docs.yml` | Linux, macOS | Host, Build-only | Links, anchors, code fences and the documented commands of every Markdown page. The code blocks of every page compile against bindings generated from the IDL of the page: Swift and Objective-C on macOS, every other language on Linux. |
| `c.yml` | Linux, Windows | Host | Every C example, including async operations, streams, modules and the accounts fixture. Windows links the runtime as a DLL. |
| `cxx.yml` | Linux | Host | Every C++ example, each generated header compiled on its own, the signature inventory, the HTTP and camera fixtures and allocation failures injected into the generated glue. |
| `compilers.yml` | Linux, Windows | Host | The C and C++ examples with GCC, Clang and MSVC. |
| `swift.yml` | macOS | Host, Simulator | Every Swift example, strict concurrency checks, the signature inventory, the fault sweep, and the audio, registry and player checks on an iOS simulator. |
| `objective-c.yml` | macOS | Host, Simulator | Every Objective-C example, each generated header compiled on its own, its Swift import names, the signature inventory, the fault sweep and checks on an iOS simulator. |
| `apple.yml` | macOS | Simulator or Build-only | The C, C++, Objective-C and Swift checks for iPadOS, tvOS, watchOS, visionOS and Mac Catalyst. A platform without a simulator runtime on the host reports build-only. |
| `kotlin.yml` | Linux, Windows, Android | Host, Emulator | Kotlin on the desktop JVM with CheckJNI, including the Kotlin and Java external type adapters and the signature inventory, and Kotlin on an Android emulator with CheckJNI. |
| `java.yml` | Linux, Windows | Host | Java on the desktop JVM with CheckJNI, the signature inventory and the fault sweep. |
| `interop.yml` | Linux, Windows, macOS | Host | C, C++, Java, Kotlin, Python, C#, Dart and, on macOS, Objective-C and Swift in one Dart process, which also runs the JVM with CheckJNI, CPython and .NET. A Flutter desktop app runs the same pairs with Flutter as one more language, and Dart in isolates of its own. Each language calls every other one with numbers, text, bytes, dates, times, identifiers, enums, flags, collections, records, variants, constants, generic records, optional values, results, interfaces, callbacks, async operations, streams, buffers, service slots, external types and the types of other modules, and the last job fails when one result is missing. |
| `interop.yml` | Android | Emulator | C, C++, Java, Kotlin, Dart and Flutter in one Flutter app, with CheckJNI. Each language calls every other one with the same cases. |
| `interop.yml` | iOS, tvOS, watchOS, visionOS, Mac Catalyst | Simulator, Host | C, C++, Objective-C and Swift in one process, and Dart and Flutter too on iOS, where a Flutter app runs them. Each language calls every other one with the same cases. Mac Catalyst runs on the host. |
| `interop.yml` | Linux | Host, Browser | C, C++, JavaScript and TypeScript in one WebAssembly instance, in Node and in headless Chromium, where a Dart program and a Flutter app join them. Each language calls every other one with the same cases. WebAssembly has one thread, so the case that calls a callback from another thread does not exist there. Dart and Flutter reach the binary through JavaScript, so JavaScript stays attached in these pairs, and `wasm.yml` checks its own close. |
| `dart.yml` | Linux, macOS, Windows | Host | Every Dart Native example, each under a time limit that prints the native stacks of a hung check. The Linux job also analyzes modules that use every type and every app type alone in every position, for Dart Native and Dart Web, and compares the signature inventory. |
| `flutter.yml` | Android, iOS, macOS, Linux, Windows, Web | Emulator, Simulator, Host, Browser | The Flutter audio and login apps on Android, iOS and macOS, the login app on Linux and Windows, and the journal app in a browser. |
| `wasm.yml` | Linux | Host, Browser | JavaScript and TypeScript in Node and headless Chromium, strict TypeScript checks, the signature inventory, generated npm packages and Dart Web. |
| `python-bindings.yml` | Linux, Windows | Host | The Python bindings on every supported CPython on Linux and on the newest one on Windows, the accounts fixture, the signature inventory and the fault sweep. |
| `csharp.yml` | Linux, Windows | Host | The C# bindings on .NET, the HTTP fixtures, the accounts fixture, the signature inventory and the fault sweep. |
| `support.yml` | Linux, macOS, Windows | Host | The native tests of the support library on every platform, with AddressSanitizer, UndefinedBehaviorSanitizer, LeakSanitizer and ThreadSanitizer, seeded faults the sanitizers must catch, a short fuzz run and the bridge baselines. Windows and macOS also share one core between two libraries, keep separate cores apart and unload a library early. |

## ▶️ Workflows You Start by Hand

| Workflow | What it runs |
| --- | --- |
| `fuzz.yml` | Fuzzes each ABI converter for the number of seconds you choose. |
| `oldest-ios.yml` | Builds the C, C++, Objective-C and Swift checks for iOS 15.0 and runs them on an iOS 15.5 simulator, which it downloads from Apple. |
| `http-live.yml` | Sends one request to a public HTTP service. Every other HTTP check uses a local server, so CI never depends on the network. |

## 🧩 Fixtures Every Language Runs

Some fixtures run in every language, so a difference between languages shows up as a failed check:

| Fixture | Languages | Where |
| --- | --- | --- |
| Accounts: sign-in and a user repository | C, C++, C#, Dart, Java, JavaScript, Kotlin, Objective-C, Python, Swift | [examples/accounts](../examples/accounts) |
| Camera frames and grayscale | C, C#, Dart, Java, JavaScript, Kotlin, Objective-C, Python, Swift | [examples/camera](../examples/camera) |
| Allocation failures in the generated glue | C++, C#, Dart, Java, JavaScript, Objective-C, Python, Swift | [examples/native-faults](../examples/native-faults) |

## 🚧 What CI Does Not Cover

- No check needs a physical device. Apple and Android checks run on simulators and emulators.
- A platform reported as build-only compiled but did not run. Its record says so.
- The fuzz, live HTTP and oldest iOS workflows run only when you start them.
- The oldest macOS, tvOS, watchOS, visionOS and Mac Catalyst versions are proven by compilation only. The compiler rejects every API that is newer than the target, but no hosted machine runs those systems.
- Android XR does not run in CI. Its emulator needs a hardware GPU with Vulkan, and the hosted Linux runners have none. The Android checks of `kotlin.yml` and the Android pairs of `interop.yml` ran by hand on the Android XR emulator of a Mac with Apple silicon, so an update of PolyGlue is not checked there automatically.
