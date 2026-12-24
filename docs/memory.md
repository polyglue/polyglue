# 🧠 Memory and Ownership

This page explains who owns each value that crosses between languages, when it is freed, and what you must free yourself. Most languages free everything for you. C frees by hand, and the other languages only need care for heavy objects and borrowed views.

## 🗺️ Contents

- [📦 Values and References](#-values-and-references)
- [📏 The Ownership Rules](#-the-ownership-rules)
- [🧹 Who Frees What in Each Language](#-who-frees-what-in-each-language)
- [📞 Callbacks](#-callbacks)
- [🧱 Buffers](#-buffers)
- [🚨 Failures and Shutdown](#-failures-and-shutdown)

## 📦 Values and References

PolyGlue passes two kinds of things.

- 📦 **Values** are records, enums, flags, variants, text, bytes, lists, sets, maps, optional values, results, dates and uuid values. A value is copied when it crosses. Each side gets its own copy, so changing it on one side never changes the other.
- 🔌 **References** are interfaces, callbacks, streams, `WeakRef<T>` values and shared buffers. A reference is not copied. Both sides reach the same object, which stays alive while any side holds a reference to it.

## 📏 The Ownership Rules

- 🎁 **A result belongs to the caller.** A value or reference an operation returns is yours to keep, pass on or free.
- 🤝 **A parameter is lent for the call.** An implementation may use what it receives during the call. To keep an interface reference longer, retain it with `polyglue_provider_retain` in C, or store it in any other language. A callback can be kept only when its lifetime allows it, as [Callbacks](#-callbacks) explains.
- 🔄 **A value keeps what it holds alive.** A record, list or optional value that holds a reference keeps that object alive until the value itself is freed.
- 🪶 **A weak reference keeps nothing alive.** A `WeakRef<T>` locks to the interface only while another owner keeps the object alive. [Weak References](idl-feature-guide.md#-weak-references) shows it in every language.
- 🧵 **Any thread may free.** A reference can be freed from any thread, and the object behind it ends after the last reference goes.
- 🚪 **A released reference fails safely.** A call through a reference you already released fails with `StaleHandle` and never reaches freed memory.

## 🧹 Who Frees What in Each Language

| Language | What frees a reference | What you do |
| --- | --- | --- |
| C | You, by hand | Zero-initialize every output. Free an owned value with its `_clear` function or `polyglue_value_clear`, and a handle with `polyglue_provider_release` or `polyglue_provider_clear`. Call `polyglue_provider_retain` to keep a handle you received as a parameter. |
| C++ | `std::shared_ptr` | Nothing. The last `shared_ptr` frees the object. |
| Swift | ARC | Nothing. ARC frees the object when the last reference goes. |
| Objective-C | ARC | Nothing. Compile the generated files with `-fobjc-arc`. |
| Kotlin, Java | The garbage collector | Nothing. Call `release()` to free a heavy object at once. |
| Dart | The garbage collector, through a finalizer | Nothing. Call `release()` to free a heavy object at once, and `await PolyGlue.close()` before an isolate ends. |
| JavaScript, TypeScript | The garbage collector | Nothing. Call `release()` to free a heavy object at once. |
| Python | Reference counting | Nothing. Call `release()` or use a `with` block to free a heavy object at once. |
| C# | The garbage collector | Nothing. Call `Dispose()` or use a `using` declaration to free a heavy object at once. |

A heavy object holds something like a camera, an open file or a network connection. `release()` and `Dispose()` free its native reference at once instead of when the collector runs. A second call does nothing. [Release a Reference Early](idl-feature-guide.md#-release-a-reference-early) shows them in every language, and the [C guide](languages/c.md#-types) explains the C cleanup functions.

## 📞 Callbacks

A callback parameter declares how long the receiver may keep it:

| Lifetime | How long it works |
| --- | --- |
| Scoped, the default | Only during the call that received it. A later call fails with `StaleHandle`. |
| `@ownership("retained")` | Until the receiver frees it, so it can be kept and called many times. |
| `@ownership("one-shot")` | One call, during the call that received it. A second call fails with `InvalidState`. |

An async operation keeps a scoped callback until the operation finishes. A callback an operation returns, or one a value holds, belongs to its reader. [Callbacks](idl-feature-guide.md#-callbacks) shows every lifetime in every language.

## 🧱 Buffers

- 👀 **`DataView` and `MutableDataView`** lend memory for one synchronous call. Read or write it during the call only. The memory is not copied, and it is invalid after the call returns.
- 🤝 **`DataRef`** shares one block of bytes between languages. It is a reference: the bytes stay alive while any side holds it.
- ✍️ **A mutable view needs the only reference to its storage.** While another reference to the same bytes exists, the call fails with `InvalidState`.

[Buffers](idl-feature-guide.md#-buffers) shows them in every language.

## 🚨 Failures and Shutdown

- ❌ **Error details belong to the caller.** In C, a failed call fills the details only when you pass a `polyglue_error_details **` output, and you free them with `polyglue_error_details_destroy`. Every other language frees them with its error object.
- 🔒 **The runtime never unloads code that can still run.** The app binary stays loaded until the process ends once a language attached to it. A separate native library that attached to the runtime of the app stays loaded until its attachment is released, even when the app unloads it earlier. Stop the threads of that library before you release the attachment.
- 🧹 **Close Dart isolates cooperatively.** `await PolyGlue.close()` releases the native references the isolate still holds, then waits until native code releases the Dart callbacks and objects it holds. A call that reaches an ended isolate fails with `ClosedContext` and never runs Dart code.
- 🚪 **A closed language keeps no working reference.** After a language closes, a call through an object, callback, weak reference or stream it still holds fails with `ClosedAttachment`, or `closedContext` in Dart, and never reaches the implementation. Releasing the object still works. [Detach a Language](threading.md#-detach-a-language) shows the call of each language.
- 💥 **A process killed from outside cannot free anything.** PolyGlue reports work that never completed as a failure and never as a success, but it cannot run cleanup in a host that is already gone.
