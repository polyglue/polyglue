# ⚙️ Runtime and ABI

This page explains what runs inside your app besides your own code: the generated bridge, the support library and the runtime they share. It also explains how PolyGlue rejects code built for another version, and what every status means.

## 🗺️ Contents

- [🧱 The Parts of an App](#-the-parts-of-an-app)
- [🌍 The Process Runtime](#-the-process-runtime)
- [🔐 Compatibility Checks](#-compatibility-checks)
- [🚦 Statuses](#-statuses)

## 🧱 The Parts of an App

| Part | Where it comes from | What it does |
| --- | --- | --- |
| Your code | You | Implements and calls the interfaces of your IDL. |
| Generated code | `polyglue generate` | Has the API of your module in each language, and the internal code that converts each value. |
| Support library | `polyglue support`, which copies it into [one folder of your project](configuration.md#-the-support-folder) | Holds the runtime, the service slots, async operations, streams and the code each language needs to reach the C ABI. |
| The C ABI | `polyglue/abi.h` of the support | The functions of the runtime, which own every reference, async operation and stream. They use only fixed-width C types, so no exception ever crosses them. |
| The app binary | Your build | One native library that holds the C++ code, the runtime and the generated native code of every module. [The App Binary](configuration.md#-the-app-binary) explains its name and how each language opens it. |

Every language talks to every other language through the C++ types of the module. A Swift call to a Kotlin implementation turns the Swift values into C++ values and those into Kotlin values, all in one process and without a file, a socket or a text format between them.

## 🌍 The Process Runtime

The runtime is created on the first call that needs it and lives until the process ends. An app never opens it, so a service slot, a `static create()` or a `static shared()` works from the first line of your program.

C is the one language that sees the runtime directly. `polyglue_runtime_context` gives a token for it, which C code needs to create a stream or a shared buffer. The [C guide](languages/c.md#-streams) shows both.

Each language attaches to the runtime once, when it first keeps a reference, sets a service or passes an object. C and C++ share one attachment, and so do Kotlin and Java. Dart attaches once per isolate, on the first call of that isolate. The runtime knows which attachment holds each reference, so a reference of a closed language fails with `ClosedAttachment`, or `closedContext` in Dart, before it reaches an implementation, and a reference another language holds fails with `InvalidOrigin`. A language detaches alone, and the others keep working. [Detach a Language](threading.md#-detach-a-language) shows the call of each one.

## 🔐 Compatibility Checks

PolyGlue rejects code built for another version instead of running it:

- 🧰 **The support folder.** `polyglue generate` and `polyglue validate` stop with `SUPPORT_FOLDER` when the support folder is missing or belongs to another version of PolyGlue, so your project never mixes two.
- 🔢 **The ABI version.** The core of the runtime and each library that borrows it compare `POLYGLUE_ABI_VERSION`, which is `5`. Another version fails with `IncompatibleAbi`.
- 📜 **The contract.** Every call into an implementation carries the fingerprint of the IDL it was built from. A caller built from a different IDL fails with `IncompatibleContract`.
- 🌐 **The WebAssembly module.** `PolyGlue.load()` rejects a `.wasm` file that was built with another version of the support with `IncompatibleAbi`, and a module compiled from another IDL fails with `IncompatibleContract`.
- 🟪 **The C# and Python code.** C# compares the IDL of every generated module with the app binary on the first call, and Python compares each module on its first use. A difference fails with `IncompatibleContract`.
- 🎯 **Dart.** The Dart support checks the ABI version and the token size of the app binary it opens.

The other languages compile against the headers of the same project, so their ABI version is fixed when you build. [Security Review](security-review.md) lists every check and the test that proves it.

## 🚦 Statuses

Every failure carries a status. Each language spells it its own way:

| Language | Example |
| --- | --- |
| C | `POLYGLUE_STALE_HANDLE` |
| C++ | `polyglue::Status::StaleHandle` |
| Swift | `.staleHandle` |
| Objective-C | `PolyGlueStatusStaleHandle` in `PolyGlueErrorDomain` |
| Kotlin, Java, JavaScript, TypeScript, C# | `PolyGlueStatus.StaleHandle` |
| Dart | `PolyGlueStatus.staleHandle` |
| Python | `PolyGlueStatus.STALE_HANDLE` |

Along with the status, every failure carries error details: the operation, the phase and a short safe message. Python and C# give you the status and the message only. [Errors](idl-feature-guide.md#-errors) shows them in every language.

| Status | What happened |
| --- | --- |
| `Ok` | The call worked. |
| `InvalidArgument` | An argument is not valid, such as text that is not UTF-8, a number out of range or an owner in C that still holds a value. |
| `InvalidDescriptor` | A value from an implementation is malformed, such as an enum value the IDL does not declare. |
| `InvalidOrigin` | A reference belongs to another runtime, or a language keeps one that another language holds. |
| `StaleHandle` | A handle was released, or a callback was used after its lifetime ended. |
| `WrongHandleKind` | A handle of one kind was passed where another kind belongs. |
| `IncompatibleContract` | The caller was built from a different IDL. |
| `IncompatibleAbi` | The caller or the binary was built for another ABI version. |
| `ClosedContext` | The context, or the Dart isolate, already closed. |
| `InvalidState` | The object cannot do this now, such as completing an operation twice. |
| `ResourceExhausted` | Memory or another limit ran out. |
| `DrainPending` | A context cannot close yet because work is still running in it. |
| `InternalError` | PolyGlue found a broken internal rule. Report it as a bug. |
| `ProviderFailed` | The implementation failed, such as by throwing an exception. |
| `Cancelled` | The operation was cancelled. |
| `DeadlineExceeded` | A Kotlin implementation ran out of its own `withTimeout`. |
| `HostLost` | The language that should finish the operation shut down first. |
| `NotReady` | The web module was not loaded with `PolyGlue.load()` yet. |
| `SchedulerRejected` | A scheduler refused to queue work. |
| `ClosedAttachment` | The language that owns the object or holds the reference is closing or already closed. |
| `MissingService` | The service slot is empty. |
| `UnsupportedCapability` | The language cannot do this, such as setting a service only C++ may implement. |
| `UnavailablePlatform` | The operation needs a newer Apple system than the one running. |
| `WrongExecutor` | The object can only be called from its own thread or isolate. |
| `ReentrantWait` | A call would wait for itself: a service that is creating its implementation on first use was called again from the same thread, or lent memory was revoked from inside its own read or write. |
| `ConversionFailed` | A value could not be converted, such as one that the adapter of an external type refused. |
| `PrecisionLoss` | A value cannot be represented exactly, such as `0.1` sent as a `float32` from Python. |
| `MissingBinary` | The app binary was not found. The message names the file. See [Troubleshooting](troubleshooting.md). |
