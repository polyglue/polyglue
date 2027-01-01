# 🧵 Threads and Isolates

This page explains which thread runs your code when languages call each other, and how to call PolyGlue from threads and isolates your app creates. The code comes from the [accounts fixture](../examples/accounts), which CI runs in every language.

## 🗺️ Contents

- [📏 The Rules Every Language Shares](#-the-rules-every-language-shares)
- [🧑‍🔧 Call From a Thread Your App Creates](#-call-from-a-thread-your-app-creates)
- [🔁 Which Thread Runs Your Implementation](#-which-thread-runs-your-implementation)
- [🛑 Cancel Work](#-cancel-work)
- [🧹 When a Thread or Isolate Ends](#-when-a-thread-or-isolate-ends)
- [🚪 Detach a Language](#-detach-a-language)

## 📏 The Rules Every Language Shares

- 🚫 **PolyGlue never starts a thread for a call.** Your app, your C++ code or your libraries own every thread that runs your code. On the JVM and in Dart, the support library only starts background threads that release what the garbage collector or an ended isolate left behind.
- 📞 **A synchronous call runs on the thread that makes it.** The caller waits until the implementation returns.
- ⏳ **An async call blocks no thread.** It returns a future, a task, a promise or a coroutine at once. The implementation completes it later, from any thread, and the result reaches the caller the way its language expects.
- 🔀 **Any thread may call.** The objects you get from PolyGlue work from any thread, so one thread can create an object and another can call it. Dart is the exception: each isolate gets its own objects.
- 🔒 **Your implementation guards its own data.** Other languages call it from their own threads, sometimes at the same time.
- 📣 **A callback an async operation receives stays valid until the operation finishes.** The implementation may call it from any thread meanwhile.

## 🧑‍🔧 Call From a Thread Your App Creates

Each example counts the users of the shared repository from a thread or isolate the app creates. The IDL declares `static shared(): UserRepository;` and `async count(): int64;`.

⚙️ **C · Count Users on a POSIX Thread**

```c
typedef struct Worker {
    repository_user_repository_ref repository;
    polyglue_token operation;
} Worker;

static void *count_on_worker(void *argument) {
    Worker *worker = argument;
    repository_user_repository_count(worker->repository, &worker->operation, NULL);
    return NULL;
}

Worker worker = {.repository = repository};
pthread_t thread;
pthread_create(&thread, NULL, count_on_worker, &worker);
pthread_join(thread, NULL);
```

Any thread may take the result with `polyglue_async_take`. A function that you pass to `polyglue_async_watch` runs on the thread that completes the operation.

🟦 **C++ · Count Users on a Worker Thread**

```cpp
int64_t counted = -1;
std::thread worker([&repository, &counted] { counted = repository->count().get(); });
worker.join();
```

`get()` blocks only the worker thread. In a coroutine, `co_await repository->count()` waits without blocking any thread.

🍎 **Swift · Count Users in a Detached Task**

```swift
let counted = try await Task.detached { try await UserRepository.shared().count() }.value
```

🅾️ **Objective-C · Count Users on a Global Queue**

```objc
dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
    [repository countWithCompletion:^(int64_t result, NSError *error) {
        NSLog(@"%lld users", result);
    }];
});
```

🤖 **Kotlin · Count Users on the IO Dispatcher**

```kotlin
val counted = withContext(Dispatchers.IO) { UserRepository.shared().count() }
```

☕ **Java · Count Users on a Worker Thread**

```java
long[] counted = {-1};
Thread worker = new Thread(() -> counted[0] = UserRepository.shared().count().join());
worker.start();
worker.join();
```

`join()` on the future blocks only the worker thread. Use `thenAccept` to get the result without blocking.

🎯 **Dart · Count Users in a Worker Isolate**

```dart
import 'dart:isolate';

import 'package:repository/repository.dart';

final counted = await Isolate.run(() async {
  try {
    return await UserRepository.shared().count();
  } finally {
    await PolyGlue.close();
  }
});
```

Each isolate attaches to the app binary on its own first call, and `PolyGlue.close()` detaches it before the isolate ends.

🟨 **JavaScript / TypeScript · Count Users on the Page's Thread**

```javascript
const counted = await UserRepository.shared().count();
```

The app binary loads into the JavaScript thread that calls `PolyGlue.load()`, and every call runs on that thread. An `await` lets the page keep working while C++ finishes.

🐍 **Python · Count Users on a Worker Thread**

```python
import asyncio

from repository.user_repository import UserRepository

counted = await asyncio.to_thread(asyncio.run, UserRepository.shared().count())
```

The worker thread runs its own event loop. PolyGlue releases the interpreter lock while native code runs, so the main loop keeps running.

🟪 **C# · Count Users on a Thread Pool Thread**

```csharp
var counted = await Task.Run(() => UserRepository.Shared().CountAsync());
```

## 🔁 Which Thread Runs Your Implementation

When another language calls an interface your language implements, the call arrives on the caller's thread. Each language then follows its own rule:

| Language | Where your implementation runs |
| --- | --- |
| C and C++ | On the caller's thread. An async implementation completes from any thread it chooses. A C++ [task](languages/cpp.md#-tasks) continues on the thread that completes or cancels each call it awaits, or always on the executor you give to `start`. |
| Swift | On the caller's thread for a synchronous operation. A `@MainActor` type runs its async operations on the main actor. The type must be `Sendable`. |
| Objective-C | On the caller's thread. PolyGlue never moves the call to the main thread. |
| Kotlin | On the caller's thread for a synchronous operation. Async operations run in the scope you give when you set the service, or on `Dispatchers.Default`. |
| Java | On the caller's thread. The future an async operation returns may complete on any thread. |
| Dart | Always on the isolate's own thread. A call from another thread waits while the isolate runs it on its event loop. |
| JavaScript | On the JavaScript thread that loaded PolyGlue. |
| Python | On the caller's thread, holding the interpreter lock. Async operations run on the event loop that was running when you set the service. |
| C# | On the caller's thread. The task an async operation returns may finish on any thread. |

The language guides give the details: [C++](languages/cpp.md), [Swift](languages/swift.md), [Objective-C](languages/objective-c.md), [Kotlin](languages/kotlin.md), [Java](languages/java.md), [Dart](languages/dart.md#-isolates), [Python](languages/python.md#-implement-async-operations) and [C#](languages/csharp.md).

Two isolates may call each other. While an isolate waits for the result of a synchronous call to a Dart implementation of another isolate, it still answers the synchronous calls that arrive for it, such as a callback it passed.

A Dart implementation needs one extra rule. Never hold the isolate inside your own native code that waits for another thread, when that thread calls back into the same isolate. The other thread would wait for the isolate, and the isolate would wait for the thread.

## 🛑 Cancel Work

Cancelling an async call ends the caller's future, task or promise as cancelled at once, and asks the implementation to stop. It does not prove that the implementation stopped its work. [Cancellation](idl-feature-guide.md#-cancellation) shows how to cancel in each language that can.

Each language hears the request in its own way when it implements the operation:

| Implementation | What happens when the caller cancels |
| --- | --- |
| C | The function given to `polyglue_async_on_cancel` runs, and `polyglue_async_cancelled` reads the request. |
| C++ | The function given to `completion.onCancel` runs, and `completion.cancelled()` reads the request. A [task](languages/cpp.md#-tasks) cancels the call it waits for. |
| Swift | PolyGlue cancels the task that runs the method, so `Task.isCancelled` is true. |
| Kotlin | PolyGlue cancels the coroutine that runs the method. |
| Java | PolyGlue cancels the `CompletableFuture` that the method returned. |
| C# | The `CancellationToken` of the method is cancelled. |
| Objective-C, Python, Dart and JavaScript | A method that already runs finishes, and its answer is ignored. |

## 🧹 When a Thread or Isolate Ends

- A thread that ends needs no cleanup. The objects it got stay valid for other threads until they are released.
- A Dart isolate calls `await PolyGlue.close()` before it ends. It clears the services the isolate set, ends its open streams and detaches it. A call that reaches an ended isolate, or one that still runs on it, fails with `ClosedContext`. See [A Dart Program Never Ends](troubleshooting.md#-a-dart-program-never-ends).
- An implementation that holds callbacks or streams releases them when its work ends, so no thread calls into a language that already shut down.

## 🚪 Detach a Language

Every language attaches to the process runtime when it first keeps a reference, sets a service or passes an object. The runtime remembers which language holds each reference. Most apps stay attached until the process ends and never think about it. Detach a language when its part of the app ends earlier, such as a plugin that the app unloads or a test that must leave nothing behind.

Detaching does three things, and only to the language that asks for it:

- 🗂️ It clears the services that language set. Services of other languages keep working.
- 🔒 It ends every reference that language still holds. A call through an old object, service, callback, weak reference or stream fails with `ClosedAttachment`, or `closedContext` in Dart, and never reaches the implementation. A stream that language was reading or never read ends, so its producer stops.
- ⏳ It waits until native code has released every object and callback of that language.

⚙️ **C · Detach C and C++**

```c
polyglue_error_details *details = NULL;
polyglue_status status = polyglue_runtime_attachment_close(5000, &details);
polyglue_error_details_destroy(details);
```

🟦 **C++ · Detach C++ and C**

```cpp
polyglue::ServiceRegistry::close(std::chrono::seconds(5));
```

🍎 **Swift · Detach Swift**

```swift
try ServiceRegistry.close(timeoutMilliseconds: 5_000)
```

🅾️ **Objective-C · Detach Objective-C**

```objc
NSError *error = nil;
[PolyGlueServiceRegistry closeWithTimeoutMilliseconds:5000 error:&error];
```

🤖 **Kotlin · Detach Kotlin and Java**

```kotlin
ServiceRegistry.close(5_000)
```

☕ **Java · Detach Java and Kotlin**

```java
ServiceRegistry.close(5_000);
```

A plugin host that loads the app in a class loader of its own calls it before it drops that class loader. The JVM can then unload the classes of the app once nothing else refers to them, and a new class loader can load the app again. An Android activity does not detach anything: when Android recreates it, the services of the app stay, and the activity sets and clears only its own.

🐍 **Python · Detach Python**

```python
from polyglue_support.services import ServiceRegistry

ServiceRegistry.close(5_000)
```

🟪 **C# · Detach C#**

```csharp
ServiceRegistry.Close(TimeSpan.FromSeconds(5));
```

🎯 **Dart · Detach the Isolate**

```dart
await PolyGlue.close();
```

🟨 **JavaScript / TypeScript · Detach JavaScript**

```js
PolyGlue.close();
```

- 🧵 **It waits on the calling thread.** In C, C++, Swift, Objective-C, Kotlin, Java, Python and C#, the call blocks for at most the time you give, so call it from a worker thread and never from the UI thread. In a Python event loop, use `await asyncio.to_thread(ServiceRegistry.close, 5_000)`, so the loop can finish its work. Dart waits without blocking its event loop. JavaScript never waits, because WebAssembly has one thread.
- ⌛ **When the time runs out.** The call fails with `DrainPending`, which Python names `DRAIN_PENDING`, because native code still holds one of your objects or a call into that language still runs, such as a callback that calls close itself. JavaScript fails with it at once. New services and objects of that language, and the calls through its old references, fail with `ClosedAttachment`, or `CLOSED_ATTACHMENT` in Python, until you call close again and it finishes. A closing language makes no calls, so clear the callbacks you gave to other languages before you close, or release the objects that keep them.
- 🔁 **Attach again.** The next use after a finished close attaches the language again, such as a new `create()` or `ServiceRegistry.get`. The old references stay closed, so get new ones. A Dart isolate or Dart Web page does not attach again, and its later calls fail with `closedContext`.
- 🤝 **Some languages leave together.** Kotlin and Java share one JVM, and C and C++ share one native attachment. Swift and Objective-C leave separately.
- 🌐 **JavaScript and Dart Web leave separately.** They share the WebAssembly binary of the page, and closing one keeps the references of the other.
- ♻️ **Releasing still works.** You may release an old reference after a close, and the garbage collector does the same.
