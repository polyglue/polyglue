# 🔌 Call Code Across Languages

An app often has a C++ core, a platform layer in Swift, Objective-C, Kotlin or Java, and maybe a Dart, JavaScript, Python or C# layer on top. PolyGlue lets every layer call code written in any other layer, as if it were written in its own language.

This page shows the two ways to reach an implementation, with the implementation and the use in every language:

- 🏭 **Direct calls.** C++ implements an interface, and every language calls its static functions, such as `Greeter.create()` for a new object or `Greeter.shared()` for the one object the whole app shares. This is the Djinni way, and it is the normal way to reach C++ code.
- 📦 **Service slots.** One shared instance of an interface for the whole app. The language that implements it sets it, and every other language gets it. Use a slot when the implementation lives in another language, such as a logger written in Swift or Kotlin that C++ calls, or when several layers must share one object that any language may replace.

## 🗺️ Contents

- [🧭 Which One Do I Use?](#-which-one-do-i-use)
- [📄 The IDL on This Page](#-the-idl-on-this-page)
- [🏭 Direct Calls: `create` and `shared`](#-direct-calls-create-and-shared)
- [🌐 Async: An HTTP Client](#-async-an-http-client)
- [📦 Service Slots](#-service-slots)
- [📝 A Service Any Language Implements: A Logger](#-a-service-any-language-implements-a-logger)
- [👀 Observe Changes](#-observe-changes)
- [✅ Check and ❌ Clear a Slot](#-check-and--clear-a-slot)
- [🪄 Create an Implementation on First Use](#-create-an-implementation-on-first-use)
- [📏 Rules Worth Knowing](#-rules-worth-knowing)
- [🚨 Errors](#-errors)
- [📚 Next Steps](#-next-steps)

## 🧭 Which One Do I Use?

| You want to… | Use | Example |
| --- | --- | --- |
| Create a new C++ object from any language | 🏭 `static create(...)` | `Greeter.create("Hi")` |
| Reach one C++ object the whole app shares | 🏭 `static shared()` | `Greeter.shared()` |
| Let any language implement something that C++ and the other layers call | 📦 Service slot | A `Logger` set by Swift, used by C++ |
| Share one object between layers and replace it at run time | 📦 Service slot | A `Logger` set by Swift, replaced by a test double |
| Pass an object for one call only | Interface argument | A listener passed to a method |

## 📄 The IDL on This Page

One small module covers every example: a `Greeter` and an async `HttpClient` that C++ implements and every language reaches with `create()` and `shared()`, and a `Logger` that any language can implement.

📄 **IDL · Describe the Network Module** (`network.idl`)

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

/// Makes HTTP requests. C++ implements it, and every other language calls it.
interface HttpClient +cpp {
    /// Returns the one HTTP client the whole app shares.
    static shared(): HttpClient;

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

📄 **IDL · Name One Method per Language**

```idl
interface Greeter +cpp {
    @swift.name("greet(person:)")
    @kotlin.name("greetPerson")
    @objc.selector("greetPerson:error:")
    greet(name: string): string;
}
```

Swift then calls `greet(person:)`, Kotlin calls `greetPerson`, Objective-C calls `greetPerson:error:`, and every other language keeps `greet`.

📄 **YAML · Declare the Network Module**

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

💻 **Shell · Generate Every Language**

```bash
polyglue generate --config module.yaml
```

## 🏭 Direct Calls: `create` and `shared`

### 🛠️ Implement It Once, in C++

The generated C++ class `Greeter` declares `create` and `shared`. You write the class that does the work and define both functions.

- `create` returns a new object every time.
- `shared` returns one object for the whole app. C++ builds a function-local `static` once, even when many threads call `shared()` at the same time, so this is a thread-safe singleton with no extra code.

🟦 **C++ · Implement the Greeter**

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

### 📞 Call It from Every Language

⚙️ **C · Greet With Create and Shared**

```c
static polyglue_status POLYGLUE_CALL print_text(void* cookie, polyglue_bytes_view text) {
    (void)cookie;
    printf("%.*s\n", (int)text.size, (const char*)text.data);
    return POLYGLUE_OK;
}

const polyglue_bytes_view hi = {(const uint8_t*)"Hi", 2};
const polyglue_bytes_view ana = {(const uint8_t*)"Ana", 3};
polyglue_token greeter = POLYGLUE_TOKEN_INIT;
polyglue_token text = POLYGLUE_TOKEN_INIT;

network_greeter_create(hi, &greeter, NULL);
network_greeter_greet(greeter, ana, &text, NULL);
polyglue_value_read(text, POLYGLUE_VALUE_UTF8, print_text, NULL, NULL);
polyglue_value_clear(&text);
polyglue_provider_release(greeter, NULL);

network_greeter_shared(&greeter, NULL);
polyglue_provider_release(greeter, NULL);
```

Every C call returns a status. Check it in real code.

🟦 **C++ · Greet With Create and Shared**

```cpp
const auto greeter = app::network::Greeter::create("Hi");
std::printf("%s\n", greeter->greet("Ana").c_str());

const auto shared = app::network::Greeter::shared();
const bool same = shared == app::network::Greeter::shared();
```

🍎 **Swift · Greet With Create and Shared**

```swift
import AppNetwork

let greeter = try Greeter.create(prefix: "Hi")
print(try greeter.greet(name: "Ana"))

let shared = try Greeter.shared()
print(try shared.greet(name: "Bia"))
```

🅾️ **Objective-C · Greet With Create and Shared**

```objc
#import "network-objc.h"

NSError *error = nil;
NKGreeter *greeter = [NKGreeter create:@"Hi" error:&error];
NSLog(@"%@", [greeter greet:@"Ana" error:&error]);

NKGreeter *shared = [NKGreeter sharedWithError:&error];
NSLog(@"%@", [shared greet:@"Bia" error:&error]);
```

🤖 **Kotlin · Greet With Create and Shared**

```kotlin
import com.example.network.Greeter

val greeter = Greeter.create("Hi")
println(greeter.greet("Ana"))

val shared = Greeter.shared()
println(shared.greet("Bia"))
```

The garbage collector releases your reference when nothing refers to it anymore. `shared` still returns the same C++ object on the next call.

☕ **Java · Greet With Create and Shared**

```java
import com.example.network.java.Greeter;

Greeter greeter = Greeter.create("Hi");
System.out.println(greeter.greet("Ana"));

Greeter shared = Greeter.shared();
System.out.println(shared.greet("Bia"));
```

🎯 **Dart · Greet With Create and Shared**

```dart
import 'package:network/network.dart';

final greeter = Greeter.create('Hi');
print(greeter.greet('Ana'));

final shared = Greeter.shared();
print(shared.greet('Bia'));
```

🟨 **JavaScript / TypeScript · Greet With Create and Shared**

```ts
import { Greeter, PolyGlue } from "./network/network.mjs";

await PolyGlue.load();

const greeter = Greeter.create("Hi");
console.log(greeter.greet("Ana"));

const shared = Greeter.shared();
console.log(shared.greet("Bia"));
```

Dart opens the app binary on its first call. On the web, JavaScript and Dart call `await PolyGlue.load()` once when the app starts, before any other call.

🐍 **Python · Greet With Create and Shared**

```python
from network.api import Greeter

greeter = Greeter.create("Hi")
print(greeter.greet("Ana"))

shared = Greeter.shared()
print(shared.greet("Bia"))
```

🟪 **C# · Greet With Create and Shared**

```csharp
using Example.Network;

var greeter = Greeter.Create("Hi");
Console.WriteLine(greeter.Greet("Ana"));

var shared = Greeter.Shared();
Console.WriteLine(shared.Greet("Bia"));
```

> 💡 You never release a reference yourself. The garbage collector, or the last reference in Swift, Objective-C and C++, releases it. When an object holds something heavy, such as a camera, a file or a connection, `release()` frees it at once in Kotlin, Java, Dart, JavaScript and Python, and `Dispose()` does in C#.

> 💡 A static function can return any interface, including one with `async` operations such as `static shared(): HttpClient`.

## 🌐 Async: An HTTP Client

Network calls are the most common async work in an app. Here C++ owns the HTTP client and every other language calls it without blocking its own thread. The network call itself is a placeholder: plug in your HTTP library where the comment says so.

### 🛠️ Implement It in C++

An async operation gets a `polyglue::Completion`. Complete it once, now or later, from any thread. PolyGlue never creates threads for you, so your HTTP library or your own thread does the waiting.

🟦 **C++ · Implement the HTTP Client**

```cpp
#include <memory>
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

std::shared_ptr<app::network::HttpClient> app::network::HttpClient::shared() {
    static const auto instance = HttpClient::wrap(std::make_shared<CppHttpClient>());
    return instance;
}
```

`shared()` keeps one client in a function-local static, which C++ creates once and safely from any thread. `wrap` binds the provider once, so every language reaches the same client.

To report a failure instead, call `done.fail(polyglue::Status::ProviderFailed)`.

### 📞 Call It from Every Language

C starts the operation and gets one call when it finishes, on the thread that completed it. The result is yours to clear.

⚙️ **C · Fetch a Page**

```c
static void POLYGLUE_CALL fetched(void* user, polyglue_status status, network_http_response_owned* response, const polyglue_error_details* details) {
    (void)user;
    (void)details;

    if (status == POLYGLUE_OK) {
        printf("%d ", response->status);
        polyglue_value_read(response->body, POLYGLUE_VALUE_UTF8, print_text, NULL, NULL);
        network_http_response_owned_clear(response);
    }
}

const polyglue_bytes_view url = {(const uint8_t*)"https://example.com", 19};
polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token client = POLYGLUE_TOKEN_INIT;

network_http_client_shared(&client, NULL);
polyglue_runtime_context(&context, NULL);
network_http_client_fetch_start_completion(context, client, url, fetched, NULL);
polyglue_provider_release(client, NULL);
```

C++ callers get a `polyglue::Future`. Call `get()` to wait, or `co_await` it in a coroutine.

🟦 **C++ · Fetch a Page**

```cpp
const auto client = app::network::HttpClient::shared();
const auto response = client->fetch("https://example.com").get();
std::printf("%d %s\n", response.status, response.body.c_str());
```

🍎 **Swift · Fetch a Page**

```swift
let client = try HttpClient.shared()
let response = try await client.fetch(url: "https://example.com")
print(response.status, response.body)
```

The completion block runs once, with the response or an error.

🅾️ **Objective-C · Fetch a Page**

```objc
NKHttpClient *client = [NKHttpClient sharedWithError:&error];
[client fetch:@"https://example.com" completion:^(NKHttpResponse *response, NSError *fetchError) {
    if (response != nil) {
        NSLog(@"%d %@", response.status, response.body);
    }
}];
```

Swift sees this method as `try await client.fetch("https://example.com")`.

`fetch` is a `suspend` function, so call it from a coroutine.

🤖 **Kotlin · Fetch a Page**

```kotlin
import com.example.network.HttpClient

scope.launch {
    val client = HttpClient.shared()
    val response = client.fetch("https://example.com")
    println("${response.status} ${response.body}")
}
```

☕ **Java · Fetch a Page**

```java
import com.example.network.java.HttpClient;
import com.example.network.java.HttpResponse;

HttpClient client = HttpClient.shared();
HttpResponse response = client.fetch("https://example.com").get();
System.out.println(response.status() + " " + response.body());
```

`fetch` returns a `CompletableFuture`, so you can also chain it with `thenApply` or `thenAccept`. Cancelling the future cancels the native operation.

🎯 **Dart · Fetch a Page**

```dart
final client = HttpClient.shared();
final response = await client.fetch('https://example.com');
print('${response.status} ${response.body}');
```

🟨 **JavaScript / TypeScript · Fetch a Page**

```ts
import { HttpClient } from "./generated/network.mjs";

const client = HttpClient.shared();
const response = await client.fetch("https://example.com");
console.log(response.status, response.body);
```

🐍 **Python · Fetch a Page**

```python
import asyncio

from network.api import HttpClient


async def main() -> None:
    client = HttpClient.shared()
    response = await client.fetch("https://example.com")
    print(response.status, response.body)


asyncio.run(main())
```

`fetch` is a coroutine, so Python awaits it inside a running event loop.

Only genuinely async operations get the `Async` suffix. Each one takes an optional `CancellationToken`.

🟪 **C# · Fetch a Page**

```csharp
using HttpClient = Example.Network.HttpClient;

var client = HttpClient.Shared();
var response = await client.FetchAsync("https://example.com");
Console.WriteLine($"{response.Status} {response.Body}");
```

A new .NET project already imports `System.Net.Http`, which has an `HttpClient` of its own. The `using` line says that the name means the one of your module.

## 📦 Service Slots

### 💡 The Idea in One Minute

- A service is an implementation of an IDL interface. There is no special keyword and no base class.
- Every interface has one slot for the whole app. `ServiceRegistry` reaches the slots.
- `set` puts an implementation in the slot. The last set wins. Only the languages that may implement the interface have `set`: the languages its markers name, or every language when it has no markers.
- `get` returns the service as the interface type. Every call goes to the implementation that is in the slot at that moment, in whatever language it lives. You can call `get` before any layer sets the service.
- `clear` empties the slot. It never brings back an earlier implementation.
- `notify` tells observers that the service changed, and `observe` lets you hear about every change.
- You never open or close anything. PolyGlue starts its runtime the first time you use it.

## 📝 A Service Any Language Implements: A Logger

`Logger` has no markers, so any language can implement it and set it. C++ then calls whichever logger is in the slot. This is how a C++ core reaches platform code such as Android's `Log` or Apple's `os_log`.

### 🟦 C++ Calls Whichever Logger Is Set

The header `polyglue/service-registry.hpp` has the C++ `ServiceRegistry`, so include it wherever you use a slot.

🟦 **C++ · Call the Logger**

```cpp
#include <polyglue/service-registry.hpp>
#include <string>

#include "network.hpp"

using app::network::Logger;

class NetworkCore {
   public:
    // C++ calls whichever Logger is in the slot, in whatever language it is written.
    static void report(const std::string& message) {
        polyglue::ServiceRegistry::get<Logger>()->log(message);
    }
};
```

### 🛠️ Implement and Set It in Every Language

C fills the generated function table with its own function, binds it in the app's runtime and sets it.

⚙️ **C · Implement and Set the Logger**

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

polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token logger = POLYGLUE_TOKEN_INIT;

polyglue_runtime_context(&context, NULL);
network_logger_bind(context, &logger_table, NULL, keep_logger, &logger);
polyglue_service_set(network_logger_service_key(), logger, NULL);
polyglue_provider_release(logger, NULL);
```

🟦 **C++ · Implement and Set the Logger**

```cpp
class ConsoleLogger final : public app::network::Logger {
   public:
    void log(std::string message) override {
        std::printf("log: %s\n", message.c_str());
    }
};

polyglue::ServiceRegistry::set<app::network::Logger>(std::make_shared<ConsoleLogger>());
```

The implementation must be `Sendable`, because other languages call it from their threads.

🍎 **Swift · Implement and Set the Logger**

```swift
final class SwiftLogger: Logger, Sendable {
    func log(message: String) throws {
        print("log:", message)
    }
}

try ServiceRegistry.set(Logger.self, SwiftLogger())
```

🅾️ **Objective-C · Implement and Set the Logger**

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

The service functions are generated as extension functions in your package. Import them from there.

🤖 **Kotlin · Implement and Set the Logger**

```kotlin
import com.example.network.Logger
import com.example.network.set
import polyglue.support.kotlin.ServiceRegistry

class KotlinLogger : Logger {
    override fun log(message: String) {
        println("log: $message")
    }
}

ServiceRegistry.set(Logger::class, KotlinLogger())
```

☕ **Java · Implement and Set the Logger**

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

🎯 **Dart · Implement and Set the Logger**

```dart
final class DartLogger implements Logger {
  @override
  void log(String message) {
    print('log: $message');
  }
}

ServiceRegistry.set<Logger>(DartLogger());
```

Dart runs its implementations on its own isolate. When C++ calls the Dart logger from one of its own threads, that thread waits while the isolate runs the logger and then receives its answer.

Every interface is a class with the same name. The class names the interface's slot.

🟨 **JavaScript / TypeScript · Implement and Set the Logger**

```ts
import { Logger } from "./generated/network.mjs";

class ConsoleLogger implements Logger {
    log(message: string): void {
        console.log("log:", message);
    }
}

ServiceRegistry.set(Logger, new ConsoleLogger());
```

🐍 **Python · Implement and Set the Logger**

```python
from network.api import Logger
from polyglue_support.services import ServiceRegistry


class PythonLogger(Logger):
    def log(self, message: str) -> None:
        print("log:", message)


ServiceRegistry.set(Logger, PythonLogger())
```

🟪 **C# · Implement and Set the Logger**

```csharp
using Example.Network;
using PolyGlue;

sealed class ConsoleLogger : Logger
{
    public void Log(string message) => Console.WriteLine($"log: {message}");
}

ServiceRegistry.Set<Logger>(new ConsoleLogger());
```

### 📞 Get It from Any Language

Any language can also get the logger back and call it, whoever set it.

⚙️ **C · Get and Call the Logger**

```c
const polyglue_bytes_view message = {(const uint8_t*)"Started", 7};
polyglue_service_get(network_logger_service_key(), &logger, NULL);
network_logger_log(logger, message, NULL);
polyglue_provider_release(logger, NULL);
```

🟦 **C++ · Get and Call the Logger**

```cpp
polyglue::ServiceRegistry::get<app::network::Logger>()->log("Started");
```

🍎 **Swift · Get and Call the Logger**

```swift
try ServiceRegistry.get(Logger.self).log(message: "Started")
```

🅾️ **Objective-C · Get and Call the Logger**

```objc
[[NKLoggerService getWithError:&error] log:@"Started" error:&error];
```

🤖 **Kotlin · Get and Call the Logger**

```kotlin
ServiceRegistry.get(Logger::class).log("Started")
```

☕ **Java · Get and Call the Logger**

```java
ServiceRegistry.get(Logger.class).log("Started");
```

🎯 **Dart · Get and Call the Logger**

```dart
ServiceRegistry.get<Logger>().log('Started');
```

🟨 **JavaScript / TypeScript · Get and Call the Logger**

```ts
ServiceRegistry.get(Logger).log("Started");
```

🐍 **Python · Get and Call the Logger**

```python
ServiceRegistry.get(Logger).log("Started")
```

🟪 **C# · Get and Call the Logger**

```csharp
ServiceRegistry.Get<Logger>().Log("Started");
```

## 👀 Observe Changes

`observe` tells you every time a layer sets, clears or notifies a service. Read the new state through the service's own methods.

⚙️ **C · Observe the Logger**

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
polyglue_token observation = POLYGLUE_TOKEN_INIT;
polyglue_service_observe(context, network_logger_service_key(), &notification, &observation, NULL);
```

Close it with `polyglue_service_observation_close(observation, NULL)`.

The handler runs on the thread that made the change and never twice at the same time. Keep the observation alive while you want signals.

🟦 **C++ · Observe the Logger**

```cpp
auto observation = polyglue::ServiceRegistry::observe<app::network::Logger>([] {
    std::printf("Logger changed\n");
});
```

`observe` returns an `AsyncStream`. It yields once at the start and again after every change.

🍎 **Swift · Observe the Logger**

```swift
for await _ in try ServiceRegistry.observe(Logger.self) {
    print("Logger changed")
}
```

🅾️ **Objective-C · Observe the Logger**

```objc
PolyGlueObjcServiceObservation *observation = [NKLoggerService observeOnQueue:dispatch_get_main_queue() handler:^{
    NSLog(@"Logger changed");
} error:&error];
```

🤖 **Kotlin · Observe the Logger**

```kotlin
import com.example.network.observe

scope.launch {
    ServiceRegistry.observe(Logger::class).collect {
        println("Logger changed")
    }
}
```

☕ **Java · Observe the Logger**

```java
ServiceChanges observation = ServiceRegistry.observe(Logger.class, () -> {
    System.out.println("Logger changed");
});
```

The listener runs once at once and again after every change, on the thread that made it. Call `observation.close()` when you no longer want signals. `ServiceChanges` is `AutoCloseable`, so a `try`-with-resources block closes it for you:

☕ **Java · Observe the Logger in a Block**

```java
try (ServiceChanges observation = ServiceRegistry.observe(Logger.class, () -> System.out.println("Logger changed"))) {
    ServiceRegistry.notify(Logger.class);
}
```

🎯 **Dart · Observe the Logger**

```dart
final subscription = ServiceRegistry.observe<Logger>().listen((_) {
  print('Logger changed');
});
```

🟨 **JavaScript / TypeScript · Observe the Logger**

```ts
const observation = ServiceRegistry.observe(Logger, () => {
    console.log("Logger changed");
});
```

🐍 **Python · Observe the Logger**

```python
observation = ServiceRegistry.observe(Logger, lambda: print("Logger changed"))
```

The function runs on a thread the runtime chooses, after every change. The collector closes the observation, and `observation.release()` closes it at once. Use a `with` block to close it when the block ends:

🐍 **Python · Observe the Logger in a Block**

```python
with ServiceRegistry.observe(Logger, lambda: print("Logger changed")):
    ServiceRegistry.set(Logger, PythonLogger())
```

🟪 **C# · Observe the Logger**

```csharp
var observation = ServiceRegistry.Observe<Logger>(() => Console.WriteLine("Logger changed"));
```

The listener runs once at once and again after every change, on the thread that made it. Call `observation.Dispose()` when you no longer want signals, or keep it in a `using` declaration:

🟪 **C# · Observe the Logger in a Block**

```csharp
using var observation = ServiceRegistry.Observe<Logger>(() => Console.WriteLine("Logger changed"));
ServiceRegistry.Notify<Logger>();
```

## ✅ Check and ❌ Clear a Slot

`contains` tells you whether the slot holds an implementation right now. `clear` empties it. A call made while the slot is empty fails with the missing service status.

⚙️ **C · Check and Clear the Logger**

```c
uint8_t present = 0;
polyglue_service_contains(network_logger_service_key(), &present, NULL);
polyglue_service_clear(network_logger_service_key(), NULL);
```

🟦 **C++ · Check and Clear the Logger**

```cpp
const bool present = polyglue::ServiceRegistry::contains<app::network::Logger>();
polyglue::ServiceRegistry::clear<app::network::Logger>();
```

🍎 **Swift · Check and Clear the Logger**

```swift
let present = try ServiceRegistry.contains(Logger.self)
try ServiceRegistry.clear(Logger.self)
```

🅾️ **Objective-C · Check and Clear the Logger**

```objc
BOOL present = [NKLoggerService containsWithError:&error];
[NKLoggerService clearWithError:&error];
```

🤖 **Kotlin · Check and Clear the Logger**

```kotlin
val present = ServiceRegistry.contains(Logger::class)
ServiceRegistry.clear(Logger::class)
```

☕ **Java · Check and Clear the Logger**

```java
boolean present = ServiceRegistry.contains(Logger.class);
ServiceRegistry.clear(Logger.class);
```

🎯 **Dart · Check and Clear the Logger**

```dart
final present = ServiceRegistry.contains<Logger>();
ServiceRegistry.clear<Logger>();
```

🟨 **JavaScript / TypeScript · Check and Clear the Logger**

```ts
const present = ServiceRegistry.contains(Logger);
ServiceRegistry.clear(Logger);
```

🐍 **Python · Check and Clear the Logger**

```python
present = ServiceRegistry.contains(Logger)
ServiceRegistry.clear(Logger)
```

🟪 **C# · Check and Clear the Logger**

```csharp
var present = ServiceRegistry.Contains<Logger>();
ServiceRegistry.Clear<Logger>();
```

The answer of `contains` can change right after you read it, because another layer can set or clear the service at any time.

## 🪄 Create an Implementation on First Use

Sometimes C++ needs a Kotlin, Java, Swift, Objective-C, Dart, JavaScript, Python or C# service before any code in that language calls it. A shop's C++ order logic, for example, wants to show "Your order shipped" while the app is still starting. Name the class in the IDL, and PolyGlue creates it the first time any language calls through the empty slot. Nobody has to set it. The [IDL feature guide](idl-feature-guide.md#-create-a-service-on-first-use) walks through the idea step by step.

📄 **IDL · Name the Kotlin Implementation**

```idl
/// Shows the shopper a notification. Kotlin implements it on Android.
@kotlin.implementation("com.example.app.AndroidNotifier")
interface Notifier +kotlin {
    show(title: string, message: string): void;
    async requestPermission(): bool;
}
```

`show` shows a notification, and `requestPermission` asks the shopper to allow notifications, which takes as long as the shopper needs to answer.

🤖 **Kotlin · Implement the Notifier**

```kotlin
package com.example.app

import com.example.shop.Notifier
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob

class AndroidNotifier : Notifier, CoroutineScope {
    override val coroutineContext = SupervisorJob() + Dispatchers.Main

    override fun show(title: String, message: String) {
        println("$title: $message")
    }

    override suspend fun requestPermission(): Boolean = true
}
```

The class needs a constructor without arguments. Because `Notifier` has an async operation, a Kotlin implementation is also a `CoroutineScope`, and its async operations run there. A real app posts through `NotificationManager` in `show` and shows the system permission prompt in `requestPermission`.

A Java app names its class the same way: mark the interface `+java` and write `@java.implementation("com.example.app.JavaNotifier")`. The class is public and has a public constructor without arguments.

☕ **Java · Implement the Notifier**

```java
package com.example.app;

import com.example.shop.java.Notifier;
import java.util.concurrent.CompletableFuture;

public final class JavaNotifier implements Notifier {
    public JavaNotifier() {}

    @Override
    public void show(String title, String message) {
        System.out.println(title + ": " + message);
    }

    @Override
    public CompletableFuture<Boolean> requestPermission() {
        return CompletableFuture.completedFuture(true);
    }
}
```

🍎 **Swift · Implement the Notifier** (with `+swift` and `@swift.implementation("AppleNotifier")`)

```swift
import Shop

final class AppleNotifier: Notifier, Sendable {
    func show(title: String, message: String) throws {
        print("\(title): \(message)")
    }

    func requestPermission() async throws -> Bool {
        true
    }
}
```

The Swift class needs an `init()` without arguments and is `Sendable`. A real app uses the UserNotifications framework in both methods. Add the generated `implementations/<module>-implementations.swift` to your app target: it creates the class, and without it the app does not link. The [Swift guide](languages/swift.md#-create-a-service-on-first-use) explains the build.

🅾️ **Objective-C · Implement the Notifier** (with `+objc` and `@objc.implementation("ShopNotifierImpl")`)

```objc
@interface ShopNotifierImpl : NSObject <ShopNotifier>
@end

@implementation ShopNotifierImpl

- (BOOL)show:(NSString *)title message:(NSString *)message error:(NSError **)error {
    NSLog(@"%@: %@", title, message);
    return YES;
}

- (void)requestPermissionWithCompletion:(void (^)(BOOL, NSError *_Nullable))completion {
    completion(YES, nil);
}

@end
```

PolyGlue finds the Objective-C class by name and creates it with `[[ShopNotifierImpl alloc] init]`. A missing class fails with `MissingService`, a class that does not conform with `IncompatibleContract`, and both messages name the class. The [Objective-C guide](languages/objective-c.md#-create-a-service-on-first-use) explains the linker flag.

🎯 **Dart · Implement the Notifier** (with `+dart` and `@dart.implementation("DartNotifier")`)

```dart
import 'package:shop/shop.dart';

final class DartNotifier implements Notifier {
  @override
  void show(String title, String message) => print('$title: $message');

  @override
  Future<bool> requestPermission() async => true;
}
```

📄 **YAML · Name the Dart Library**

```yaml
targets:
  dart:
    implementations: lib/notifier.dart
```

The library sits in the `lib` folder of your app package, and the generated package depends on your app package. The class needs a constructor without arguments. When an isolate first uses the module, it offers the class, and PolyGlue builds it on that isolate at the first call that reaches it. Like any Dart implementation, it runs on that isolate, and a call from another thread waits for it. If C++ calls before any isolate used the module, the call fails with `NotReady` and says so. When the isolate calls `await PolyGlue.close()`, the service it created is cleared, and the next call creates the class again on an isolate that still uses the module. The [Dart guide](languages/dart.md#-named-implementations) has the details.

🟨 **JavaScript · Implement the Notifier** (with `+js` and `@javascript.implementation("WebNotifier")`)

```js
export class WebNotifier {
    show(title, message) {
        console.log(`${title}: ${message}`);
    }

    async requestPermission() {
        return true;
    }
}
```

📄 **YAML · Name the JavaScript Module**

```yaml
targets:
  wasm:
    implementations: ./notifier.mjs
```

A real web app creates a `Notification` in `show` and calls `Notification.requestPermission()` in `requestPermission`. The generated JavaScript imports the module as it is written, so a relative path starts from the generated file. The class needs a constructor without arguments. If C++ calls before the app imported the generated module, the call fails with `NotReady` and says so. A module that does not export the class fails with `MissingService` and names it. The [JavaScript guide](languages/javascript.md#-named-implementations) has the details.

🐍 **Python · Implement the Notifier** (with `+python` and `@python.implementation("shop_app.notices.PythonNotifier")`)

```python
from shop.api import Notifier


class PythonNotifier(Notifier):
    def show(self, title: str, message: str) -> None:
        print(f"{title}: {message}")

    async def request_permission(self) -> bool:
        return True
```

PolyGlue imports the module, creates the class without arguments and checks that it is a `Notifier`, all while it holds the interpreter lock. Python must be running, which it is whenever your app imported the app binary. An import error or an exception in the constructor fails with `ProviderFailed` and its text. The coroutines of `request_permission` run on the event loop of the thread that made the first call, so make it from a thread with a running loop.

🟪 **C# · Implement the Notifier** (with `+csharp` and `@csharp.implementation("Example.App.DesktopNotifier")`)

```csharp
using Example.Shop;

namespace Example.App;

public sealed class DesktopNotifier : Notifier
{
    public void Show(string title, string message) => Console.WriteLine($"{title}: {message}");

    public Task<bool> RequestPermissionAsync(CancellationToken cancellationToken) => Task.FromResult(true);
}
```

The C# class has a public constructor without arguments. The generated code lists it before any code of your assembly runs, and C# lets native code create it after its first PolyGlue call. If C++ asks first, the call fails with `NotReady` and says so.

🟦 **C++ · Show a Notification First**

```cpp
polyglue::ServiceRegistry::get<shop::Notifier>()->show("Order shipped", "Your coffee is on its way.");
```

⚙️ **C · Show a Notification First**

```c
polyglue_token notifier = POLYGLUE_TOKEN_INIT;
const polyglue_bytes_view title = {(const uint8_t*)"Order shipped", 13};
const polyglue_bytes_view message = {(const uint8_t*)"Your coffee is on its way.", 26};

polyglue_service_get(shop_notifier_service_key(), &notifier, NULL);
shop_notifier_show(notifier, title, message, NULL);
polyglue_provider_release(notifier, NULL);
```

The first call creates the named class on the calling thread, once for the whole process. Every other language gets the service with its usual `get`.

- ✋ **A set comes first.** If a layer sets the service before the first call, PolyGlue never creates the named class.
- 👀 **Looking does not create.** `get`, `contains` and `observe` never create it. Only a call does.
- 🧹 **Clear is final.** After `clear`, the class is not created again. Set the service yourself if you need it back.
- 💥 **A failed creation is not retried.** If the constructor throws, the call that started it fails with `ProviderFailed`, and later calls fail with `MissingService`. The error details of both name the class and repeat the constructor's message, so you see exactly what went wrong.
- 🌐 **One web binary.** With `targets.dart.web`, Dart Web and JavaScript share one WebAssembly binary, so an interface can name only one of their classes.

## 📏 Rules Worth Knowing

- 🏆 **The last set wins.** Every reference obtained earlier with `get` reaches the new implementation from its next call on, in every language. A call that already started finishes on the implementation it started on.
- 🧹 **Clear never restores.** After `clear`, the slot stays empty until a layer sets it again.
- 🔒 **Protect your own data.** Other languages call your implementation from their own threads. Guard its state with your language's lock: `std::mutex` in C++, a pthread mutex in C, `NSLock` in Swift, `@synchronized` in Objective-C, `synchronized` in Kotlin and Java, `lock` in C# and `threading.Lock` in Python. Dart and JavaScript need no lock, because their implementations always run on one thread.
- 🚪 **Leaving layers clean up.** When a layer leaves before the app ends, such as a Dart isolate that calls `await PolyGlue.close()`, PolyGlue clears the slots that layer set. [Detach a Language](threading.md#-detach-a-language) shows the call of each language.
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

## 📚 Next Steps

- 🚀 [Getting started](getting-started.md) builds a first module from scratch.
- 📖 [IDL feature guide](idl-feature-guide.md) lists everything you can write in an IDL file.
- ⚙️ [Configuration](configuration.md) explains `module.yaml`.
- 🌍 Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Objective-C](languages/objective-c.md), [Kotlin](languages/kotlin.md), [Java](languages/java.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).
