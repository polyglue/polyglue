# 🔌 Call code across languages

An app often has a C++ core, a platform layer in Swift, Objective-C, Kotlin or Java, and maybe a Dart, JavaScript, Python or C# layer on top. PolyGlue lets every layer call code written in any other layer, as if it were written in its own language.

This page shows the two ways to reach an implementation, with the implementation and the use in every language:

- 🏭 **Direct calls.** C++ implements an interface, and every language calls its static functions, such as `Greeter.create()` for a new object or `Greeter.shared()` for the one object the whole app shares. This is the Djinni way, and it is the normal way to reach C++ code.
- 📦 **Service slots.** One shared instance of an interface for the whole app. The language that implements it sets it, and every other language gets it. Use a slot when the implementation lives in another language, such as a logger written in Swift or Kotlin that C++ calls, or when several layers must share one object that any language may replace.

## 🗺️ Contents

- [🧭 Which one do I use?](#-which-one-do-i-use)
- [📄 The IDL on this page](#-the-idl-on-this-page)
- [🏭 Direct calls: `create` and `shared`](#-direct-calls-create-and-shared)
- [📦 Service slots](#-service-slots)
- [🌐 Async: an HTTP client service](#-async-an-http-client-service)
- [📝 A service any language implements: a logger](#-a-service-any-language-implements-a-logger)
- [👀 Observe changes](#-observe-changes)
- [✅ Check and ❌ clear a slot](#-check-and--clear-a-slot)
- [🪄 Create an implementation on first use](#-create-an-implementation-on-first-use)
- [📏 Rules worth knowing](#-rules-worth-knowing)
- [🚨 Errors](#-errors)
- [📚 Next steps](#-next-steps)

## 🧭 Which one do I use?

| You want to… | Use | Example |
| --- | --- | --- |
| Create a new C++ object from any language | 🏭 `static create(...)` | `Greeter.create("Hi")` |
| Reach one C++ object the whole app shares | 🏭 `static shared()` | `Greeter.shared()` |
| Let any language implement something that C++ and the other layers call | 📦 Service slot | A `Logger` set by Swift, used by C++ |
| Share one object between layers and replace it at run time | 📦 Service slot | An `HttpClient` set by C++, swapped in tests |
| Pass an object for one call only | Interface argument | A listener passed to a method |

## 📄 The IDL on this page

One small module covers every example: a `Greeter` that C++ implements, an async `HttpClient` that C++ shares as a service, and a `Logger` that any language can implement.

📄 **IDL** (`network.idl`)

```idl
/// The answer to an HTTP request.
record HttpResponse {
    status: int32;
    body: string;
}

/// Builds greetings. C++ implements it, and every other language calls it.
interface Greeter +cpp {
    /// Creates a new greeter every time you call it.
    static create(prefix: string): Greeter;

    /// Returns the one greeter the whole app shares.
    static shared(): Greeter;

    greet(name: string): string;
}

/// Makes HTTP requests. One client is shared by the whole app as a service.
interface HttpClient +cpp {
    /// Sends a GET request and waits for the answer without blocking the caller.
    async fetch(url: string): HttpResponse;
}

/// Writes log lines. Any language can implement it, and C++ calls it.
interface Logger {
    log(message: string): void;
}
```

- `+cpp` says C++ implements the interface. Every other language only calls it, and only C++ can set it as a service.
- An interface without markers, like `Logger`, can be implemented in any language.
- `static` operations exist only on interfaces C or C++ implements. The other languages call them directly.
- When you add annotations, put each one on its own line above the declaration. Here each language gets its own name for one method:

📄 **IDL**

```idl
interface Greeter +cpp {
    @swift.name("greet(person:)")
    @kotlin.name("greetPerson")
    @objc.selector("greetPerson:error:")
    greet(name: string): string;
}
```

Swift then calls `greet(person:)`, Kotlin calls `greetPerson`, Objective-C calls `greetPerson:error:`, and every other language keeps `greet`.

🛠️ **module.yaml**

```yaml
module:
  name: network
sources: [network.idl]
targets:
  c: {}
  cpp:
    namespace: app::network
  swift:
    module: AppNetwork
  objc:
    module: NetworkKit
    prefix: NK
  kotlin:
    package: com.example.network
  java:
    package: com.example.network.java
  dart:
    package: network
  wasm: {}
  csharp:
    namespace: Example.Network
```

💻 **Shell**

```bash
polyglue generate --config module.yaml
```

> 🐍 **Python** cannot generate a module that has an `async` operation yet, so the Python snippets on this page come from the same IDL without `HttpClient`.

## 🏭 Direct calls: `create` and `shared`

### 🛠️ Implement it once, in C++

The generated C++ class `Greeter` declares `create` and `shared`. You write the class that does the work and define both functions.

- `create` returns a new object every time.
- `shared` returns one object for the whole app. C++ builds a function-local `static` once, even when many threads call `shared()` at the same time, so this is a thread-safe singleton with no extra code.

🟦 **C++**

```cpp
#include <memory>
#include <string>
#include <utility>

#include "network.hpp"

namespace app::network {

class CppGreeter final : public Greeter {
   public:
    explicit CppGreeter(std::string prefix) : storedPrefix(std::move(prefix)) {}

    std::string greet(std::string name) override {
        return storedPrefix + ", " + name + "!";
    }

   private:
    std::string storedPrefix;
};

std::shared_ptr<Greeter> Greeter::create(std::string prefix) {
    return std::make_shared<CppGreeter>(std::move(prefix));
}

std::shared_ptr<Greeter> Greeter::shared() {
    // C++ builds a function-local static once, even when many threads call shared() at the same time.
    static const auto instance = std::make_shared<CppGreeter>("Hello");
    return instance;
}

}  // namespace app::network
```

Compile this file and the generated `network.cpp` into your C++ core. Every language below calls these two functions.

### 📞 Call it from every language

⚙️ **C**

```c
static polyglue_status POLYGLUE_CALL print_text(void* cookie, polyglue_bytes_view text) {
    (void)cookie;
    printf("%.*s\n", (int)text.size, (const char*)text.data);
    return POLYGLUE_OK;
}

const polyglue_bytes_view hi = {(const uint8_t*)"Hi", 2};
const polyglue_bytes_view ana = {(const uint8_t*)"Ana", 3};
polyglue_token greeter = {{0, 0}, 0, 0};
polyglue_token text = {{0, 0}, 0, 0};

network_greeter_create(hi, &greeter, NULL);
network_greeter_greet(greeter, ana, &text, NULL);
polyglue_value_read(text, POLYGLUE_VALUE_UTF8, print_text, NULL);
polyglue_value_clear(&text);
polyglue_provider_release(greeter);

network_greeter_shared(&greeter, NULL);
polyglue_provider_release(greeter);
```

Every C call returns a status. Check it in real code.

🟦 **C++**

```cpp
const auto greeter = app::network::Greeter::create("Hi");
std::printf("%s\n", greeter->greet("Ana").c_str());

const auto shared = app::network::Greeter::shared();
const bool same = shared == app::network::Greeter::shared();
```

🍎 **Swift**

```swift
import AppNetwork

let greeter = try Greeter.create(prefix: "Hi")
print(try greeter.greet(name: "Ana"))

let shared = try Greeter.shared()
print(try shared.greet(name: "Bia"))
```

🅾️ **Objective-C**

```objc
#import "NetworkKit.h"

NSError *error = nil;
NKGreeter *greeter = [NKGreeter create:@"Hi" error:&error];
NSLog(@"%@", [greeter greet:@"Ana" error:&error]);

NKGreeter *shared = [NKGreeter sharedWithError:&error];
NSLog(@"%@", [shared greet:@"Bia" error:&error]);
```

🤖 **Kotlin**

```kotlin
import com.example.network.Greeter

val greeter = Greeter.create("Hi")
println(greeter.greet("Ana"))

val shared = Greeter.shared()
println(shared.greet("Bia"))
```

The garbage collector releases your reference when nothing refers to it anymore. `shared` still returns the same C++ object on the next call.

☕ **Java**

```java
import com.example.network.java.Greeter;

Greeter greeter = Greeter.create("Hi");
System.out.println(greeter.greet("Ana"));

Greeter shared = Greeter.shared();
System.out.println(shared.greet("Bia"));
```

🎯 **Dart**

```dart
import 'package:network/network.dart';

final greeter = Greeter.create('Hi');
print(greeter.greet('Ana'));

final shared = Greeter.shared();
print(shared.greet('Bia'));
```

🟨 **JavaScript / TypeScript**

```ts
import { Greeter, PolyGlue } from "./network/network.mjs";

await PolyGlue.load();

const greeter = Greeter.create("Hi");
console.log(greeter.greet("Ana"));

const shared = Greeter.shared();
console.log(shared.greet("Bia"));
```

Dart opens the app binary on its first call. On the web, JavaScript and Dart call `await PolyGlue.load()` once when the app starts, before any other call.

🐍 **Python**

```python
from network.api import Greeter

greeter = Greeter.create("Hi")
print(greeter.greet("Ana"))

shared = Greeter.shared()
print(shared.greet("Bia"))
```

🟪 **C#**

```csharp
using Example.Network;

var greeter = Greeter.Create("Hi");
Console.WriteLine(greeter.Greet("Ana"));

var shared = Greeter.Shared();
Console.WriteLine(shared.Greet("Bia"));
```

> 💡 You never release a reference yourself. The garbage collector, or the last reference in Swift, Objective-C and C++, releases it. When an object holds something heavy, such as a camera, a file or a connection, `release()` frees it at once in Kotlin, Java, Dart, JavaScript and Python, and `Dispose()` does in C#.

> 💡 A static function can return any interface, including one with `async` operations such as `static shared(): HttpClient`. Python is the exception for now, because it has no async calls yet. On this page the async `HttpClient` is reached through a service slot, which every language shares.

## 📦 Service slots

### 💡 The idea in one minute

- A service is an implementation of an IDL interface. There is no special keyword and no base class.
- Every interface has one slot for the whole app. `ServiceRegistry` reaches the slots.
- `set` puts an implementation in the slot. The last set wins. Only the languages that may implement the interface have `set`: the languages its markers name, or every language when it has no markers.
- `get` returns the service as the interface type. Every call goes to the implementation that is in the slot at that moment, in whatever language it lives. You can call `get` before any layer sets the service.
- `clear` empties the slot. It never brings back an earlier implementation.
- `notify` tells observers that the service changed, and `observe` lets you hear about every change.
- You never open or close anything. PolyGlue starts its runtime the first time you use it.

### 🚀 Start the C++ core

The C++ core sets its services in its own startup function, like any other initialization your app already does. A small `extern "C"` function lets the platform layers call it once. No exception crosses the C boundary.

🟦 **C++**

```cpp
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>

namespace app::network {

class NetworkCore {
   public:
    static void start() {
        polyglue::ServiceRegistry::set<HttpClient>(std::make_shared<CppHttpClient>());
    }
};

}  // namespace app::network

extern "C" bool network_core_start(void) {
    try {
        app::network::NetworkCore::start();
        return true;
    } catch (const polyglue::RuntimeError&) {
        return false;
    }
}
```

`CppHttpClient` is the async implementation shown in the next section.

## 🌐 Async: an HTTP client service

Network calls are the most common async work in an app. Here C++ owns the HTTP client and every other language calls it without blocking its own thread. The network call itself is a placeholder: plug in your HTTP library where the comment says so.

### 🛠️ Implement it in C++

An async operation gets a `polyglue::Completion`. Complete it once, now or later, from any thread. PolyGlue never creates threads for you, so your HTTP library or your own thread does the waiting.

🟦 **C++**

```cpp
#include <polyglue/service-registry.hpp>
#include <thread>

#include "network.hpp"

namespace app::network {

class CppHttpClient final : public HttpClient::Provider {
   public:
    void fetch(std::string url, polyglue::Completion<HttpResponse> done) override {
        // Replace this thread with your HTTP library. PolyGlue never creates threads for you.
        std::thread([url = std::move(url), done = std::move(done)] {
            const HttpResponse response{200, "Downloaded " + url};
            done.complete(response);
        }).detach();
    }
};

}  // namespace app::network
```

To report a failure instead, call `done.fail(polyglue::Status::ProviderFailed)`.

### 📞 Call it from every language

⚙️ **C**

C starts the operation and gets one call when it finishes, on the thread that completed it. The result is yours to clear.

```c
static void POLYGLUE_CALL fetched(void* user, polyglue_status status, network_http_response_owned* response) {
    (void)user;

    if (status == POLYGLUE_OK) {
        printf("%d ", response->status);
        polyglue_value_read(response->body, POLYGLUE_VALUE_UTF8, print_text, NULL);
        network_http_response_owned_clear(response);
    }
}

const polyglue_bytes_view url = {(const uint8_t*)"https://example.com", 19};
polyglue_token context = {{0, 0}, 0, 0};
polyglue_token client = {{0, 0}, 0, 0};

polyglue_runtime_context(&context);
polyglue_service_get(network_http_client_service_key(), &client);
network_http_client_fetch_start_completion(context, client, url, fetched, NULL);
polyglue_provider_release(client);
```

🟦 **C++**

C++ callers get a `polyglue::Future`. Call `get()` to wait, or `co_await` it in a coroutine.

```cpp
const auto client = polyglue::ServiceRegistry::get<app::network::HttpClient>();
const auto response = client->fetch("https://example.com").get();
std::printf("%d %s\n", response.status, response.body.c_str());
```

🍎 **Swift**

```swift
let client = try ServiceRegistry.get(HttpClient.self)
let response = try await client.fetch(url: "https://example.com")
print(response.status, response.body)
```

🅾️ **Objective-C**

The completion block runs once, with the response or an error.

```objc
NKHttpClient *client = [NKHttpClientService getWithError:&error];
[client fetch:@"https://example.com" completion:^(NKHttpResponse *response, NSError *fetchError) {
    if (response != nil) {
        NSLog(@"%d %@", response.status, response.body);
    }
}];
```

Swift sees this method as `try await client.fetch("https://example.com")`.

🤖 **Kotlin**

`fetch` is a `suspend` function, so call it from a coroutine.

```kotlin
import com.example.network.HttpClient
import com.example.network.get
import polyglue.support.ServiceRegistry

scope.launch {
    val client = ServiceRegistry.get(HttpClient::class)
    val response = client.fetch("https://example.com")
    println("${response.status} ${response.body}")
}
```

☕ **Java**

```java
import com.example.network.java.HttpClient;
import com.example.network.java.HttpResponse;
import polyglue.support.ServiceRegistry;

HttpClient client = ServiceRegistry.get(HttpClient.class);
HttpResponse response = client.fetch("https://example.com").get();
System.out.println(response.status() + " " + response.body());
```

`fetch` returns a `CompletableFuture`, so you can also chain it with `thenApply` or `thenAccept`. Cancelling the future cancels the native operation.

🎯 **Dart**

```dart
final client = ServiceRegistry.get<HttpClient>();
final response = await client.fetch('https://example.com');
print('${response.status} ${response.body}');
```

🟨 **JavaScript / TypeScript**

```ts
import { HttpClient } from "./generated/network.mjs";

const client = ServiceRegistry.get(HttpClient);
const response = await client.fetch("https://example.com");
console.log(response.status, response.body);
```

🐍 **Python**

Not available yet: Python cannot generate a module with `async` operations.

🟪 **C#**

Only genuinely async operations get the `Async` suffix. Each one takes an optional `CancellationToken`.

```csharp
using PolyGlue;

var client = ServiceRegistry.Get<HttpClient>();
var response = await client.FetchAsync("https://example.com");
Console.WriteLine($"{response.Status} {response.Body}");
```

## 📝 A service any language implements: a logger

`Logger` has no markers, so any language can implement it and set it. C++ then calls whichever logger is in the slot. This is how a C++ core reaches platform code such as Android's `Log` or Apple's `os_log`.

### 🟦 C++ calls whichever logger is set

`report` belongs to the same `NetworkCore` class that starts the core.

🟦 **C++**

```cpp
class NetworkCore {
   public:
    // C++ calls whichever Logger is in the slot, in whatever language it is written.
    static void report(const std::string& message) {
        polyglue::ServiceRegistry::get<Logger>()->log(message);
    }
};
```

### 🛠️ Implement and set it in every language

⚙️ **C**

C fills the generated function table with its own function, binds it in the app's runtime and sets it.

```c
static polyglue_status POLYGLUE_CALL c_log(void* cookie, polyglue_bytes_view message, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    printf("log: %.*s\n", (int)message.size, (const char*)message.data);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL keep_logger(void* cookie) {
    (void)cookie;
}

static const network_logger_table logger_table = {{POLYGLUE_ABI_VERSION, sizeof(network_logger_table)}, c_log};

polyglue_token context = {{0, 0}, 0, 0};
polyglue_token logger = {{0, 0}, 0, 0};

polyglue_runtime_context(&context);
network_logger_bind(context, &logger_table, NULL, keep_logger, &logger);
polyglue_service_set(network_logger_service_key(), logger);
polyglue_provider_release(logger);
```

🟦 **C++**

```cpp
class ConsoleLogger final : public app::network::Logger {
   public:
    void log(std::string message) override {
        std::printf("log: %s\n", message.c_str());
    }
};

polyglue::ServiceRegistry::set<app::network::Logger>(std::make_shared<ConsoleLogger>());
```

🍎 **Swift**

The implementation must be `Sendable`, because other languages call it from their threads.

```swift
final class SwiftLogger: Logger, Sendable {
    func log(message: String) throws {
        print("log:", message)
    }
}

try ServiceRegistry.set(Logger.self, SwiftLogger())
```

🅾️ **Objective-C**

```objc
@interface ObjcLogger : NSObject <NKLogger>
@end

@implementation ObjcLogger

- (BOOL)log:(NSString *)message error:(NSError **)error {
    (void)error;
    NSLog(@"log: %@", message);
    return YES;
}

@end

[NKLoggerService set:[[ObjcLogger alloc] init] error:&error];
```

🤖 **Kotlin**

The service functions are generated as extension functions in your package. Import them from there.

```kotlin
import com.example.network.Logger
import com.example.network.set
import polyglue.support.ServiceRegistry

class KotlinLogger : Logger {
    override fun log(message: String) {
        println("log: $message")
    }
}

ServiceRegistry.set(Logger::class, KotlinLogger())
```

☕ **Java**

```java
import com.example.network.java.Logger;
import polyglue.support.ServiceRegistry;

final class JavaLogger implements Logger {
    @Override
    public void log(String message) {
        System.out.println("log: " + message);
    }
}

ServiceRegistry.set(Logger.class, new JavaLogger());
```

🎯 **Dart**

```dart
final class DartLogger implements Logger {
  @override
  void log(String message) {
    print('log: $message');
  }
}

ServiceRegistry.set<Logger>(DartLogger());
```

Dart runs its implementations only on its own isolate. Another language reaches a Dart logger only while Dart is calling into native code through PolyGlue. When C++ must call the logger from its own threads, implement it in Swift, Kotlin, Java or C++ instead.

🟨 **JavaScript / TypeScript**

Every interface has a runtime export with the same name. It is the token for its slot.

```ts
import { Logger } from "./generated/network.mjs";

class ConsoleLogger implements Logger {
    log(message: string): void {
        console.log("log:", message);
    }
}

ServiceRegistry.set(Logger, new ConsoleLogger());
```

🐍 **Python**

```python
from network.api import Logger
from polyglue_support.services import ServiceRegistry


class PythonLogger(Logger):
    def log(self, message: str) -> None:
        print("log:", message)


ServiceRegistry.set(Logger, PythonLogger())
```

🟪 **C#**

```csharp
using Example.Network;
using PolyGlue;

sealed class ConsoleLogger : Logger
{
    public void Log(string message) => Console.WriteLine($"log: {message}");
}

ServiceRegistry.Set<Logger>(new ConsoleLogger());
```

### 📞 Get it from any language

Any language can also get the logger back and call it, whoever set it.

⚙️ **C**

```c
const polyglue_bytes_view message = {(const uint8_t*)"Started", 7};
polyglue_service_get(network_logger_service_key(), &logger);
network_logger_log(logger, message, NULL);
polyglue_provider_release(logger);
```

🟦 **C++**

```cpp
polyglue::ServiceRegistry::get<app::network::Logger>()->log("Started");
```

🍎 **Swift**

```swift
try ServiceRegistry.get(Logger.self).log(message: "Started")
```

🅾️ **Objective-C**

```objc
[[NKLoggerService getWithError:&error] log:@"Started" error:&error];
```

🤖 **Kotlin**

```kotlin
ServiceRegistry.get(Logger::class).log("Started")
```

☕ **Java**

```java
ServiceRegistry.get(Logger.class).log("Started");
```

🎯 **Dart**

```dart
ServiceRegistry.get<Logger>().log('Started');
```

🟨 **JavaScript / TypeScript**

```ts
ServiceRegistry.get(Logger).log("Started");
```

🐍 **Python**

```python
ServiceRegistry.get(Logger).log("Started")
```

🟪 **C#**

```csharp
ServiceRegistry.Get<Logger>().Log("Started");
```

## 👀 Observe changes

`observe` tells you every time a layer sets, clears or notifies a service. Read the new state through the service's own methods.

⚙️ **C**

```c
static void POLYGLUE_CALL count_signal(void* data) {
    ++*(int*)data;
}

static void POLYGLUE_CALL keep_counter(void* data) {
    (void)data;
}

/* context comes from polyglue_runtime_context, as in the async example. */
int signals = 0;
polyglue_notification notification = {&signals, count_signal, keep_counter};
polyglue_token observation = {{0, 0}, 0, 0};
polyglue_service_observe(context, network_http_client_service_key(), &notification, &observation);
```

Close it with `polyglue_service_observation_close(observation)`.

🟦 **C++**

The handler runs on the thread that made the change and never twice at the same time. Keep the observation alive while you want signals.

```cpp
auto observation = polyglue::ServiceRegistry::observe<app::network::HttpClient>([] {
    std::printf("HttpClient changed\n");
});
```

🍎 **Swift**

`observe` returns an `AsyncStream`. It yields once at the start and again after every change.

```swift
for await _ in try ServiceRegistry.observe(HttpClient.self) {
    print("HttpClient changed")
}
```

🅾️ **Objective-C**

```objc
PolyGlueObjcServiceObservation *observation = [NKHttpClientService observeOnQueue:dispatch_get_main_queue() handler:^{
    NSLog(@"HttpClient changed");
} error:&error];
```

🤖 **Kotlin**

```kotlin
import com.example.network.observe

scope.launch {
    ServiceRegistry.observe(HttpClient::class).collect {
        println("HttpClient changed")
    }
}
```

☕ **Java**

Not available yet: Java has no `observe`.

🎯 **Dart**

```dart
final subscription = ServiceRegistry.observe<HttpClient>().listen((_) {
  print('HttpClient changed');
});
```

🟨 **JavaScript / TypeScript**

```ts
const observation = ServiceRegistry.observe(HttpClient, () => {
    console.log("HttpClient changed");
});
```

🐍 **Python**

Not available yet: Python has no `observe`.

🟪 **C#**

Not available yet: C# has no `observe`.

## ✅ Check and ❌ clear a slot

`contains` tells you whether the slot holds an implementation right now. `clear` empties it. A call made while the slot is empty fails with the missing service status.

⚙️ **C**

```c
uint8_t present = 0;
polyglue_service_contains(network_logger_service_key(), &present);
polyglue_service_clear(network_logger_service_key());
```

🟦 **C++**

```cpp
const bool present = polyglue::ServiceRegistry::contains<app::network::Logger>();
polyglue::ServiceRegistry::clear<app::network::Logger>();
```

🍎 **Swift**

```swift
let present = try ServiceRegistry.contains(Logger.self)
try ServiceRegistry.clear(Logger.self)
```

🅾️ **Objective-C**

```objc
BOOL present = [NKLoggerService containsWithError:&error];
[NKLoggerService clearWithError:&error];
```

🤖 **Kotlin**

```kotlin
val present = ServiceRegistry.contains(Logger::class)
ServiceRegistry.clear(Logger::class)
```

☕ **Java**

```java
boolean present = ServiceRegistry.contains(Logger.class);
ServiceRegistry.clear(Logger.class);
```

🎯 **Dart**

```dart
final present = ServiceRegistry.contains<Logger>();
ServiceRegistry.clear<Logger>();
```

🟨 **JavaScript / TypeScript**

```ts
const present = ServiceRegistry.contains(Logger);
ServiceRegistry.clear(Logger);
```

🐍 **Python**

```python
present = ServiceRegistry.contains(Logger)
ServiceRegistry.clear(Logger)
```

🟪 **C#**

```csharp
var present = ServiceRegistry.Contains<Logger>();
ServiceRegistry.Clear<Logger>();
```

The answer of `contains` can change right after you read it, because another layer can set or clear the service at any time.

## 🪄 Create an implementation on first use

Sometimes C++ needs a Kotlin, Java, Swift, Objective-C, Dart, JavaScript, Python or C# service before any code in that language calls it. Name the class in the IDL, and PolyGlue creates it the first time any language calls through the empty slot. Nobody has to set it.

📄 **IDL · Name the Kotlin Implementation**

```text
/// Keeps the sign-in token. Kotlin implements it on Android.
@kotlin.implementation("com.example.app.AndroidTokenStore")
interface TokenStore +kotlin {
    token(): string;
    async refresh(): string;
}
```

🤖 **Kotlin · Implement the Token Store**

```kotlin
package com.example.app

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import shop.TokenStore

class AndroidTokenStore : TokenStore, CoroutineScope {
    override val coroutineContext = SupervisorJob() + Dispatchers.IO

    @Volatile private var current = ""

    override fun token(): String = current

    override suspend fun refresh(): String {
        current = "fresh-token"
        return current
    }
}
```

The class needs a constructor without arguments. Because `TokenStore` has an async operation, a Kotlin implementation is also a `CoroutineScope`, and its async operations run there.

A Java app names its class the same way: mark the interface `+java` and write `@java.implementation("com.example.app.JavaTokenStore")`. The class is public and has a public constructor without arguments.

☕ **Java · Implement the Token Store**

```java
package com.example.app;

import java.util.concurrent.CompletableFuture;
import shop.TokenStore;

public final class JavaTokenStore implements TokenStore {
    private volatile String current = "";

    public JavaTokenStore() {}

    @Override
    public String token() {
        return current;
    }

    @Override
    public CompletableFuture<String> refresh() {
        current = "fresh-token";
        return CompletableFuture.completedFuture(current);
    }
}
```

🍎 **Swift · Implement the Token Store** (with `+swift` and `@swift.implementation("SwiftTokenStore")`)

```swift
import Shop
import Synchronization

final class SwiftTokenStore: TokenStore, Sendable {
    private let current = Mutex("")

    func token() throws -> String {
        current.withLock { $0 }
    }

    func refresh() async throws -> String {
        current.withLock { $0 = "fresh-token" }
        return "fresh-token"
    }
}
```

The Swift class needs an `init()` without arguments and is `Sendable`. Add the generated `implementations/<module>-implementations.swift` to your app target: it creates the class, and without it the app does not link. The [Swift guide](languages/swift.md#create-a-service-on-first-use) explains the build.

🅾️ **Objective-C · Implement the Token Store** (with `+objc` and `@objc.implementation("ShopTokenStoreImpl")`)

```objc
@interface ShopTokenStoreImpl : NSObject <ShopTokenStore>
@end

@implementation ShopTokenStoreImpl

- (nullable NSString *)tokenWithError:(NSError **)error {
    return @"token";
}

- (void)refreshWithCompletion:(void (^)(NSString *_Nullable, NSError *_Nullable))completion {
    completion(@"fresh-token", nil);
}

@end
```

PolyGlue finds the Objective-C class by name and creates it with `[[ShopTokenStoreImpl alloc] init]`. A missing class fails with `MissingService`, a class that does not conform with `IncompatibleContract`, and both messages name the class. The [Objective-C guide](languages/objective-c.md#create-a-service-on-first-use) explains the linker flag.

🎯 **Dart · Implement the Token Store** (with `+dart` and `@dart.implementation("DartTokenStore")`)

```dart
import 'package:shop/shop.dart';

final class DartTokenStore implements TokenStore {
  String current = '';

  @override
  String token() => current;

  @override
  Future<String> refresh() async {
    current = 'fresh-token';
    return current;
  }
}
```

📄 **YAML · Name the Dart Library**

```yaml
targets:
  dart:
    implementations: lib/token_store.dart
```

The library sits in the `lib` folder of your app package, and the generated package depends on your app package. The class needs a constructor without arguments. When an isolate first uses the module, it offers the class, and PolyGlue builds it on that isolate at the first call that reaches it. Like any Dart implementation, it runs only while that isolate is calling into native code. If C++ calls before any isolate used the module, the call fails with `NotReady` and says so. When the isolate calls `await PolyGlue.close()`, the service it created is cleared, and the next call creates the class again on an isolate that still uses the module. The [Dart guide](languages/dart.md#named-implementations) has the details.

🟨 **JavaScript · Implement the Token Store** (with `+js` and `@javascript.implementation("JsTokenStore")`)

```js
export class JsTokenStore {
    #current = "";

    token() {
        return this.#current;
    }

    async refresh() {
        this.#current = "fresh-token";
        return this.#current;
    }
}
```

📄 **YAML · Name the JavaScript Module**

```yaml
targets:
  wasm:
    implementations: ./token-store.mjs
```

The generated JavaScript imports the module as it is written, so a relative path starts from the generated file. The class needs a constructor without arguments. If C++ calls before the app imported the generated module, the call fails with `NotReady` and says so. A module that does not export the class fails with `MissingService` and names it. The [JavaScript guide](languages/javascript.md#named-implementations) has the details.

🐍 **Python · Implement the Token Store** (with `+python` and `@python.implementation("shop_app.services.PythonTokenStore")`)

```python
from shop.api import TokenStore


class PythonTokenStore(TokenStore):
    def token(self) -> str:
        return "token"
```

PolyGlue imports the module, creates the class without arguments and checks that it is a `TokenStore`, all while it holds the interpreter lock. Python must be running, which it is whenever your app imported the app binary. An import error or an exception in the constructor fails with `ProviderFailed` and its text.

🟪 **C# · Implement the Token Store** (with `+csharp` and `@csharp.implementation("Example.App.DesktopTokenStore")`)

```csharp
namespace Example.App;

public sealed class DesktopTokenStore : TokenStore
{
    public string Token()
    {
        return "token";
    }
}
```

The C# class has a public constructor without arguments. The generated code lists it before any code of your assembly runs, and C# lets native code create it after its first PolyGlue call. If C++ asks first, the call fails with `NotReady` and says so.

🟦 **C++ · Call the Token Store First**

```cpp
auto tokens = polyglue::ServiceRegistry::get<shop::TokenStore>();
auto token = tokens->token();
```

The first call creates the named class on the calling thread, once for the whole process. Every other language gets the service with its usual `get`.

- ✋ **A set comes first.** If a layer sets the service before the first call, PolyGlue never creates the named class.
- 👀 **Looking does not create.** `get`, `contains` and `observe` never create it. Only a call does.
- 🧹 **Clear is final.** After `clear`, the class is not created again. Set the service yourself if you need it back.
- 💥 **A failed creation is not retried.** If the constructor throws, the call that started it fails with `ProviderFailed`, and later calls fail with `MissingService`. The error details of both name the class and repeat the constructor's message, so you see exactly what went wrong.
- 🧭 **Python and C# only for sync interfaces.** They do not implement async operations yet, so they cannot name an implementation of an interface that has them.
- 🌐 **One web binary.** With `targets.dart.web`, Dart Web and JavaScript share one WebAssembly binary, so an interface can name only one of their classes.

## 📏 Rules worth knowing

- 🏆 **The last set wins.** Every reference obtained earlier with `get` reaches the new implementation from its next call on, in every language. A call that already started finishes on the implementation it started on.
- 🧹 **Clear never restores.** After `clear`, the slot stays empty until a layer sets it again.
- 🔒 **Protect your own data.** Other languages call your implementation from their own threads. Guard its state with your language's lock: `std::mutex` in C++, a pthread mutex in C, `Mutex` in Swift, `@synchronized` in Objective-C, `synchronized` in Kotlin and Java, `lock` in C# and `threading.Lock` in Python. Dart and JavaScript need no lock, because their implementations always run on one thread.
- 🚪 **Leaving layers clean up.** When a layer leaves before the app ends, such as a Dart isolate that calls `await PolyGlue.close()`, PolyGlue clears the slots that layer set.
- 🎬 **A bigger example.** [examples/player](../examples/player) builds a media player with the same pattern: C++ sets a silent player, then Swift, Objective-C, Kotlin, Dart or JavaScript replaces it with a real one, and C++ controls whichever player is set.

## 🚨 Errors

Each language reports a failure in its own way and with its own status names.

| Status | ⚙️ C | 🟦 C++ | 🍎 Swift | 🅾️ Objective-C | 🤖 Kotlin | ☕ Java | 🎯 Dart | 🟨 JS/TS | 🐍 Python | 🟪 C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Missing service | `POLYGLUE_MISSING_SERVICE` | `polyglue::Status::MissingService` | `.missingService` | `PolyGlueStatusMissingService` | `PolyGlueStatus.MissingService` | `PolyGlueStatus.MissingService` | `PolyGlueStatus.missingService` | `PolyGlueStatus.MissingService` | `PolyGlueStatus.MISSING_SERVICE` | `PolyGlueStatus.MissingService` |
| Incompatible contract | `POLYGLUE_INCOMPATIBLE_CONTRACT` | `polyglue::Status::IncompatibleContract` | `.incompatibleContract` | `PolyGlueStatusIncompatibleContract` | `PolyGlueStatus.IncompatibleContract` | `PolyGlueStatus.IncompatibleContract` | `PolyGlueStatus.incompatibleContract` | `PolyGlueStatus.IncompatibleContract` | `PolyGlueStatus.INCOMPATIBLE_CONTRACT` | `PolyGlueStatus.IncompatibleContract` |
| Missing app binary | `POLYGLUE_MISSING_BINARY` | `polyglue::Status::MissingBinary` | `.missingBinary` | `PolyGlueStatusMissingBinary` | `PolyGlueStatus.MissingBinary` | `PolyGlueStatus.MissingBinary` | `PolyGlueStatus.missingBinary` | `PolyGlueStatus.MissingBinary` | `PolyGlueStatus.MISSING_BINARY` | `PolyGlueStatus.MissingBinary` |

- 🟦 C++ throws `polyglue::RuntimeError`.
- 🍎 Swift, 🤖 Kotlin and ☕ Java throw `PolyGlueRuntimeError`.
- 🅾️ Objective-C returns an `NSError`.
- 🎯 Dart, 🟨 JavaScript and 🐍 Python throw `PolyGlueError`.
- 🟪 C# throws `PolyGlueException`.
- ⚙️ C returns the status.

A failure of the implementation itself reaches the caller with its status and message. PolyGlue never tries another implementation.

## 📚 Next steps

- 🚀 [Getting started](getting-started.md) builds a first module from scratch.
- 📖 [IDL feature guide](idl-feature-guide.md) lists everything you can write in an IDL file.
- ⚙️ [Configuration](configuration.md) explains `module.yaml`.
- 🌍 Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Objective-C](languages/objective-c.md), [Kotlin](languages/kotlin.md), [Java](languages/java.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).
