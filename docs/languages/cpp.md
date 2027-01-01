# 🟦 PolyGlue for C++

C++ is the most complete PolyGlue target. Every IDL feature that PolyGlue generates today is available in C++20, and C++ is usually where the shared core of an app lives. This page shows how to build the generated code, implement and call interfaces, share services through service slots and use each IDL feature.

## 🛠️ Generate and Build

Declare the target in `module.yaml` and generate.

📄 **YAML · Declare the Demo Module**

```yaml
module:
  name: demo
sources: [demo.idl]
targets:
  cpp:
    namespace: app::demo
```

💻 **Shell · Write the Support and the Code**

```bash
polyglue support --config module.yaml
polyglue generate --config module.yaml
```

📁 **Files · The Generated Code and the Support**

```text
module.yaml
demo.idl
polyglue-manifest.json    The list of generated files
generated/
  cpp/demo/               The C++ API, one header for each type
  bridge/                 Internal code that connects the API to the runtime
  support/                The PolyGlue support, one copy for the app
    c/  core/  cpp/  cmake/
```

Your code includes only the headers of `cpp`. The files of `bridge` compile with your app, and you never open them.

🛠️ **CMake · Add the Generated Code to Your CMake Project**

```cmake
cmake_minimum_required(VERSION 3.25)
project(demo LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

add_library(app-core STATIC app-core.cpp)
set_target_properties(app-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
polyglue_add_module(app-core generated LANGUAGES cpp)
```

`polyglue_add_module` compiles the generated sources, adds the header folders and links the support. A target that links `app-core` gets the header folders and the support too. [CMake](../build-integration.md#-cmake) explains the function, and lists what another build system compiles.

- **Several modules.** Call the function once for each module. The build compiles each part of the support once.
- **Several languages.** Name every language the binary serves, such as `LANGUAGES cpp kotlin`. See [The App Binary](../configuration.md#-the-app-binary).

### 📄 Include What You Use

Each record, variant, enum, interface and callback has its own header with the name of the type, so `HttpReply` in the module `demo` is in `demo/HttpReply.hpp`. Lists, maps, optional values and results use the C++ standard library and `polyglue::Result`, so they have no header. Each header compiles on its own. Your code includes the header of each declaration it uses.

🟦 **C++ · Include One Interface**

```cpp
#include <demo/Store.hpp>
```

- The folder follows the module name, so a module `app.shop` has the folder `app/shop/`.
- All constants of a module are in `demo/Constants.hpp`.
- A header only declares an interface that it passes around, as a forward declaration. Include the header of that interface before you call it.

Put `generated/cpp` on the include path, never the `demo` folder inside it. A record named `Time` creates `demo/Time.hpp`, and the header of a system library can have the same name.

## 📅 The Runtime

PolyGlue starts its runtime by itself the first time you use it, and it lives until the app ends. You never open or close it. Services, streams and `DataRef` storage all belong to it.

The C++ API uses C++ types only, such as `polyglue::Status`, `std::span` and `std::string`.

## 🧩 Implement an Interface

Every IDL interface becomes an abstract class. Derive from it, and pass the object as a `std::shared_ptr`.

📄 **IDL · Describe a Store With a Count and a Rename**

```idl
interface Store {
    count(): int32;
    rename(name: string): string;
}
```

🟦 **C++ · Implement the Store in Memory**

```cpp
class MemoryStore final : public app::demo::Store {
   public:
    int32_t count() override { return 3; }
    std::string rename(std::string name) override { return name + "!"; }
};
```

Throw `polyglue::RuntimeError` with a status to report a failure. The caller in any language receives that status. `std::bad_alloc` becomes `polyglue::Status::ResourceExhausted`. Any other exception becomes `polyglue::Status::ProviderFailed`, and its `what()` becomes the safe message the caller receives with the name of the failing operation. A failed call on a proxy throws `polyglue::RuntimeError` whose `details()` hold the operation, phase and message the other side published, and whose `what()` returns that message. A failed runtime function, such as slicing a `DataRef` past its end, throws the same error with the function name as the operation and `runtime` as the phase.

## 🔌 Static Factories

Mark an interface `+cpp` and declare a `static` operation, and C++ declares it in the generated class for you to define:

🟦 **C++ · Define the Greeter Factory**

```cpp
std::shared_ptr<app::demo::Greeter> app::demo::Greeter::create(std::string prefix) {
    return std::make_shared<CppGreeter>(std::move(prefix));
}
```

Every other language calls `Greeter.create(...)` directly. This code comes from [examples/greetings](../../examples/greetings).

C++ calls the static operations of an interface marked `+c` like any other static operation, and [the C guide](c.md#-static-operations-implemented-in-c) shows how C implements them.

A factory can also return an interface with async operations. `create()` returns a new object, and `shared()` returns one object that every caller in every language shares.

📄 **IDL · Describe an HTTP Client**

```idl
record HttpResponse {
    status: int32;
    body: string;
}

interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🟦 **C++ · Implement the HTTP Client With Create and Shared**

```cpp
#include <demo/HttpClient.hpp>
#include <demo/HttpResponse.hpp>
#include <memory>
#include <string>

namespace app {

class CppHttpClient final : public app::demo::HttpClient {
   public:
    void fetch(std::string url, polyglue::Completion<app::demo::HttpResponse> completion) override {
        // Hand the request to your HTTP stack and complete when the response arrives, from any thread.
        completion.complete(app::demo::HttpResponse{200, "Hello from " + url});
    }
};

}  // namespace app

std::shared_ptr<app::demo::HttpClient> app::demo::HttpClient::create() {
    return std::make_shared<app::CppHttpClient>();
}

std::shared_ptr<app::demo::HttpClient> app::demo::HttpClient::shared() {
    static const auto instance = std::make_shared<app::CppHttpClient>();
    return instance;
}
```

`shared()` keeps one client in a function-local static, which C++ creates once and safely from any thread. Every language reaches the same client.

🟦 **C++ · Fetch a Page With the Shared Client**

```cpp
auto client = app::demo::HttpClient::shared();
const auto response = client->fetch("https://example.com").get();
```

`get()` blocks the calling thread until the response arrives. In a C++ coroutine, `co_await client->fetch(url)` waits without blocking the thread. [Tasks](#-tasks) shows how to write one.

## 🗂️ Set and Use Services

Every interface has one service slot for the whole app. Set your implementation so other layers can use it, and get services that other layers set.

🟦 **C++ · Set the Store Service and Call It**

```cpp
polyglue::ServiceRegistry::set<app::demo::Store>(std::make_shared<MemoryStore>());

std::shared_ptr<app::demo::Store> store = polyglue::ServiceRegistry::get<app::demo::Store>();
int32_t total = store->count();
```

`get` returns a proxy that reaches the implementation in the slot at the time of each call, in whatever language it lives. You can call `get` before any layer sets the service. A call made while the slot is empty throws `polyglue::RuntimeError` whose `status()` is `polyglue::Status::MissingService`.

The last set wins. When Swift or Kotlin sets a `Store` later, the same `store` reaches that one. `clear<I>()` empties the slot and never brings back an earlier implementation. `contains<I>()` tells you whether the slot holds an implementation right now.

Other languages call your implementation from their own threads, so protect its data with your own lock.

`close(timeout)` detaches C++ from the app binary, together with C. It clears the services they set and waits until the other languages release their objects. Every reference C++ still holds then fails with `ClosedAttachment`, and the next use attaches C++ again. Most programs never call it, because the process ends. [Detach a Language](../threading.md#-detach-a-language) explains when to use it.

🟦 **C++ · Detach C++**

```cpp
polyglue::ServiceRegistry::close(std::chrono::seconds(5));
```

[Call code across languages](../cross-layer-calls.md#-service-slots) shows services in every language, and [examples/player](../../examples/player) implements and uses a media player in C++ and in every other language.

## 🔢 Types

| IDL | C++ |
| --- | --- |
| `bool` | `bool` |
| `int8` to `int64` | `int8_t` to `int64_t` |
| `uint8` to `uint64` | `uint8_t` to `uint64_t` |
| `float32`, `float64` | `float`, `double` |
| `string` | `std::string` |
| `bytes` | `std::vector<std::uint8_t>` |
| `optional<T>` | `std::optional<T>` |
| `array<T>`, `list<T>` | `std::vector<T>` |
| `set<K>`, `map<K, V>` | `std::set<K>`, `std::map<K, V>` |
| `date` | `std::chrono::year_month_day` |
| `time` | `std::chrono::microseconds` since midnight |
| `timestamp` | `std::chrono::sys_time<std::chrono::microseconds>` |
| `duration` | `std::chrono::nanoseconds` |
| `uuid` | `polyglue::Uuid`, 16 bytes in network order with `parse` and `string` for the canonical text form |
| `Result<T, E>` | `polyglue::Result<T, E>` |
| record | `struct` |
| enum | `enum class` with the declared values |
| flags | a class with `\|`, `&`, `^`, `~` and `fromBits` |
| variant | a struct with a `std::variant` member named `value` |
| interface | `std::shared_ptr<Interface>` |
| callback | `std::function` |
| `async callback` | `polyglue::AsyncCallback` |
| `Stream<T>` | `polyglue::StreamSource<T>` |
| `DataView`, `MutableDataView` | `std::span<const std::uint8_t>`, `std::span<std::uint8_t>` |
| `DataRef` | `polyglue::DataRef` |
| `WeakRef<T>` | `polyglue::WeakRef<T>` |

## ✨ Features

Each feature is explained with the same IDL in the [IDL feature guide](../idl-feature-guide.md). This section shows the C++ side.

### 📦 Records and Default Values

📄 **IDL · Describe Settings With a Default Retry Count**

```idl
record Settings {
    retries: int32 = 3;
    verbose: bool;
}
```

🟦 **C++ · Create Settings and Change the Retries**

```cpp
app::demo::Settings settings{.verbose = true};
settings.retries = 5;
```

A record is a plain aggregate, such as `Point{1, 2}`. A field that you do not write keeps its default. Name the fields you set, as above, so a default never shifts the others.

Two records are equal with `==` when every field is equal. Lists, maps, optionals, results and variants compare their contents. Every NaN equals every other NaN, and `0.0` differs from `-0.0`, so a record always equals its own copy. A record that holds an interface, a callback, a `DataRef` or a `WeakRef`, at any depth, has no `==`, because those fields are references, not values. Records have no `std::hash`, because their fields can change.

🟦 **C++ · Compare Two Settings**

```cpp
app::demo::Settings first{.verbose = true};
app::demo::Settings second{.verbose = true};
bool same = first == second;
```

### 🏷️ Enums and Flags

📄 **IDL · Describe an Availability and Sharing Rights**

```idl
enum Availability { Idle = 0, Busy = 1 }
flags Sharing { Read = 1, Write = 2 }
```

🟦 **C++ · Pick an Availability and Combine Sharing Rights**

```cpp
auto availability = app::demo::Availability::Busy;
auto sharing = app::demo::Sharing::Read | app::demo::Sharing::Write;
auto checked = app::demo::Sharing::fromBits(3);
```

`fromBits` throws `polyglue::RuntimeError` with `polyglue::Status::InvalidArgument` for unknown bits.

### ❔ Optional Values, Arrays, Lists, Sets and Maps

📄 **IDL · Describe a Catalog That Finds and Counts Tags**

```idl
interface Catalog {
    find(key: optional<string>): optional<int32>;
    tags(names: list<string>): map<string, int32>;
}
```

🟦 **C++ · Find a Product and Count Its Tags**

```cpp
std::optional<int32_t> found = catalog->find("apple");
std::map<std::string, int32_t> counts = catalog->tags({"new", "sale"});
```

A record or a variant can list itself, directly or through others, as in [examples/native-recursive-records](../../examples/native-recursive-records/garden-cpp.cpp). It must reach itself through a list, because an optional or a map value would hold it in place.

📄 **IDL · Describe Branches That Hold More Branches**

```idl
record Branch {
    name: string;
    children: list<Branch>;
}

interface Garden {
    graft(tree: Branch): Branch;
}
```

🟦 **C++ · Graft a Small Tree and Get a Copy Back**

```cpp
const app::demo::Branch root{"r", {{"m", {{"a", {}}, {"b", {}}}}}};
const app::demo::Branch copy = garden->graft(root);
```

### 🔀 Variants

📄 **IDL · Describe a Shape That Can Be a Circle or Empty**

```idl
variant Shape { Circle: float64; Empty; }
```

🟦 **C++ · Make a Circle and Check for Empty**

```cpp
app::demo::Shape shape{app::demo::Shape::Circle{2.0}};

if (std::holds_alternative<app::demo::Shape::Empty>(shape.value)) {
    return;
}
```

A case can hold a `Result` or a `DataRef`. It can also hold interfaces directly or inside a record, an optional, a list, a map, a nested list or a `Result`. The variant keeps each one alive while it holds it.

📄 **IDL · Describe a Lead That Can Be One Agent or a Board of Agents**

```idl
variant Lead {
    Solo: Agent;
    Board: map<string, Agent>;
    Tiers: list<list<Agent>>;
}
```

`Scout` is your C++ class that implements `Agent`.

🟦 **C++ · Make a Board Lead**

```cpp
app::demo::Lead lead{app::demo::Lead::Board{{{"desk", std::make_shared<Scout>("Jo")}}}};
```

### 📅 Date and Time

📄 **IDL · Describe a Calendar That Finds the Next Day**

```idl
interface Calendar {
    next(day: date): timestamp;
    snooze(at: time, by: duration): time;
}
```

🟦 **C++ · Ask the Calendar About a Date and a Time**

```cpp
using namespace std::chrono;
sys_time<microseconds> when = calendar->next(year{2026} / November / 30);
microseconds alarm = calendar->snooze(hours{9} + minutes{30}, minutes{10});
hh_mm_ss clock{alarm};
```

A `time` counts microseconds from midnight, and `std::chrono::hh_mm_ss` splits it into hours, minutes and seconds. A time below zero or from 24 hours on, or a date that does not exist, fails the call with `polyglue::Status::InvalidArgument`. A `duration` counts nanoseconds, so an overload or a variant keeps a time and a duration apart. Pass `microseconds` or `nanoseconds` to such an overload, because `minutes` converts to both.

### 📌 Constants

📄 **IDL · Describe a Size Limit**

```idl
const MaxItems: int32 = 10;
```

🟦 **C++ · Size an Array With the Limit**

```cpp
std::array<int32_t, app::demo::MAX_ITEMS> slots{};
```

Optional constants become `std::optional`, and a `bytes` constant, written as a list of numbers from 0 to 255, becomes a `const std::vector<std::uint8_t>`. Optional numbers, booleans, enums and flags stay `constexpr`. This example comes from [examples/native-value-constants](../../examples/native-value-constants/settings-cpp.cpp).

📄 **IDL · Describe a Signature and a Retry Count**

```idl
const Signature: bytes = [80, 0, 255];
const Retries: optional<int32> = 3;
```

🟦 **C++ · Read the Retries and the Signature**

```cpp
static_assert(*app::demo::RETRIES == 3);
const std::vector<std::uint8_t>& signature = app::demo::SIGNATURE;
```

#### 📇 Constants of an Interface

Constants of an interface are `static constexpr` members of its class, such as `shop::BannerKind::LARGE`, and text is a `std::string_view`. The [IDL feature guide](../idl-feature-guide.md#-constants-of-an-interface) shows the IDL and every language.

### ⏳ Async Operations

📄 **IDL · Describe a Photo Loader That Loads Later**

```idl
interface PhotoLoader {
    async load(id: int32): string;
}
```

Callers receive a `polyglue::Future<T>`. Call `get()` to wait, or `co_await` it in a [task](#-tasks), which blocks no thread.

🟦 **C++ · Load a Photo and Wait for It**

```cpp
std::string photo = photos->load(7).get();
```

An async operation has two forms in the class. The caller uses the one that returns a `polyglue::Future`. The implementation overrides the one that receives a `polyglue::Completion` and completes it once, from any thread.

🟦 **C++ · Implement the Photo Loader on Disk**

```cpp
class DiskPhotoLoader final : public app::demo::PhotoLoader {
   public:
    void load(int32_t id, polyglue::Completion<std::string> completion) override {
        workers.submit([id, completion = std::move(completion)]() mutable {
            completion.complete("photo-" + std::to_string(id) + ".jpg");
        });
    }
};
```

Pass the object as a `std::shared_ptr<app::demo::PhotoLoader>`. A call through it gives the future, because the class of the implementation hides that form.

`completion.fail(status, message)` reports a failure. PolyGlue never starts a thread for you: run blocking work on your own executor.

### 🧵 Tasks

A task is a C++ coroutine: a function that waits with `co_await` and holds no thread while it waits. Return `polyglue::Task<T>` from it, or `polyglue::Task<>` when it has no result. Use a task when an async operation calls other async operations. This code is based on [examples/native-async](../../examples/native-async).

📄 **IDL · Describe a Page Loader That Uses a Web Client**

```idl
interface WebClient {
    async get(url: string): string;
}

interface PageLoader {
    async open(url: string): string;
}
```

🟦 **C++ · Implement the Page Loader With a Task**

```cpp
#include <demo/PageLoader.hpp>
#include <demo/WebClient.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <utility>

class CppPageLoader final : public app::demo::PageLoader {
   public:
    void open(std::string url, polyglue::Completion<std::string> completion) override { load(std::move(url)).start(std::move(completion)); }

   private:
    static polyglue::Task<std::string> load(std::string url) {
        auto client = polyglue::ServiceRegistry::get<app::demo::WebClient>();
        const auto page = co_await client->get(std::move(url));
        co_return "<main>" + page + "</main>";
    }
};
```

- ▶️ **`start` runs the task and answers the caller.** Nothing of a task runs before `start`, or before another task awaits it.
- ⚠️ **A failure reaches the caller.** A `polyglue::RuntimeError` keeps its status and its message. Any other exception fails the call with `Status::ProviderFailed` and the text of the exception, except `std::bad_alloc`, which gives `Status::ResourceExhausted`.
- 🛑 **A cancellation reaches the call the task waits for.** `start` uses `completion.onCancel` for this. When you already called it on the same completion, the call fails with `Status::InvalidState`.
- 🧹 **The task ends first.** Its parameters and variables are destroyed before the caller receives the result.

A task also awaits other tasks, so you can split long work into small functions. Each task runs once: write `co_await load(url)`, or `co_await std::move(task)` for a task in a variable.

#### 🧑‍🔧 Run a Task on Your Own Threads

PolyGlue creates no thread. A task begins on the thread that calls `start` and continues on the thread that completes each call it awaits, or on the one that cancels. That can be the main thread of the app.

Pass an executor to choose the thread. It is a function that receives the next step of the task and runs it on a thread of yours.

🟦 **C++ · Load a Page on the Workers of the App**

```cpp
class WorkerPageLoader final : public app::demo::PageLoader {
   public:
    void open(std::string url, polyglue::Completion<std::string> completion) override {
        load(std::move(url)).start(std::move(completion), [](std::function<void()> step) { workers.submit(std::move(step)); });
    }

   private:
    static polyglue::Task<std::string> load(std::string url) {
        auto client = polyglue::ServiceRegistry::get<app::demo::WebClient>();
        co_return co_await client->get(std::move(url));
    }
};
```

The task begins on the workers and returns to them after each call that made it wait, also after a failure or a cancellation. Awaiting another task takes no extra trip through the workers.

The executor runs each step once. When it throws instead of taking the first step, `start` passes the exception on, and inside an operation the call fails with its message. After the first step it must take every step and never throw, so keep the workers alive until their tasks end.

#### 🧹 Clean Up After a Cancellation

When the caller cancels, the `co_await` that waits throws a `polyglue::RuntimeError` with `Status::Cancelled`. Catch it to clean up, then throw it again.

🟦 **C++ · Save a Page and Remove a Half-Written File**

```cpp
class PageSaver {
   public:
    static polyglue::Task<> save(std::shared_ptr<app::demo::WebClient> client, std::string url, std::filesystem::path file) {
        try {
            std::ofstream output(file);
            output << co_await client->get(url + "/header");
            output << co_await client->get(url + "/body");
        } catch (const polyglue::RuntimeError&) {
            std::filesystem::remove(file);
            throw;
        }
    }
};
```

The code after a cancellation still runs, and it may await other tasks. Every other call it awaits is cancelled at once, also when its result is already there.

#### ⏰ Wait for a Timer of Your App

A `polyglue::AsyncCallback` turns a completion into something a task can await. Use it for a timer, a queue or any other work that ends later.

🟦 **C++ · Wait Half a Second Before a Request**

```cpp
#include <polyglue/async-callback.hpp>

class PatientLoader {
   public:
    static polyglue::Task<std::string> load(std::shared_ptr<app::demo::WebClient> client, std::string url) {
        const polyglue::AsyncCallback<void(std::int32_t)> pause = [](std::int32_t milliseconds, polyglue::Completion<void> completion) { timer.schedule(milliseconds, std::move(completion)); };
        co_await pause(500);
        co_return co_await client->get(std::move(url));
    }
};
```

`timer` is your own object. It calls `complete()` on the completion when the time is over. Give it a function with `completion.onCancel` to stop the timer when the caller cancels.

A task awaits any other object that supports `co_await` too, but a cancellation does not reach it, and the task does not return to its executor after it.

#### 🚀 Start Work That Nobody Waits For

`detach` starts a `polyglue::Task<>` without a completion. It takes an executor too.

🟦 **C++ · Warm the Cache in the Background**

```cpp
class CacheWarmer {
   public:
    static void begin(std::shared_ptr<app::demo::WebClient> client) { warm(std::move(client)).detach(); }

   private:
    static polyglue::Task<> warm(std::shared_ptr<app::demo::WebClient> client) {
        try {
            (void)co_await client->get("https://example.com");
        } catch (const polyglue::RuntimeError& error) {
            std::printf("The cache stays cold: %s\n", error.what());
        }
    }
};
```

Nobody receives its failure, so catch it inside. An exception that leaves a detached task ends the program, as in a `std::thread`.

#### ⚠️ What to Avoid

- 📦 **Take parameters by value.** The task still runs after the caller returned, so a reference can point to something that is gone. A member function that is not `static` uses its object the same way, so keep the object alive until the task ends.
- 🪤 **Do not write a task as a lambda with captures.** The captures end with the lambda, before the task does. Pass the values as parameters.
- 🔒 **Do not hold a lock during a `co_await`.** The task can continue on another thread, and a mutex must be unlocked by the thread that locked it.
- ⛔ **Do not call `get()` on a future inside a task.** It blocks the thread that may have to bring the answer.
- 🔀 **Cancel what you start in parallel.** A cancellation reaches only the call the task waits for at that moment. A future that you drop does not tell its implementation to stop, so call `cancel()` on it first.
- 🌐 **On the Web, keep a `try` that awaits out of loops.** Put it in a task of its own, as [A C++ Coroutine Aborts on the Web](../troubleshooting.md#-a-c-coroutine-aborts-on-the-web) shows.

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces and `DataRef` values inside a list, a record, an optional, a map, a `Result` or a variant. The operation keeps every one of them alive until it ends, and the completed value keeps them until you take it, so neither side has to hold them. The `Loader.keep` operation in [examples/native-data-values](../../examples/native-data-values) passes a page of `DataRef` values this way. This code is based on [examples/native-async-references](../../examples/native-async-references).

📄 **IDL · Describe a Crew That Gathers Agents**

```idl
record Team {
    lead: Agent;
    name: string;
}

interface Crew {
    async gather(agents: list<Agent>): list<Agent>;
    async form(team: Team): Team;
}
```

`Scout` is your C++ class that implements `Agent`.

🟦 **C++ · Gather Agents and Form a Team**

```cpp
auto members = crew->gather({std::make_shared<Scout>("Cy"), std::make_shared<Scout>("Di")}).get();
auto team = crew->form(app::demo::Team{std::make_shared<Scout>("Ed"), "night"}).get();
```

🟦 **C++ · Answer Later With the Agents You Received**

```cpp
class NightCrew final : public app::demo::Crew {
   public:
    void gather(std::vector<std::shared_ptr<app::demo::Agent>> members, polyglue::Completion<std::vector<std::shared_ptr<app::demo::Agent>>> completion) override {
        completion.complete(std::move(members));
    }

    void form(app::demo::Team team, polyglue::Completion<app::demo::Team> completion) override {
        completion.complete(std::move(team));
    }
};
```

### ⏳ Static Async Operations

A `static async` operation of a `+cpp` interface has the same two forms. You define the one that takes a `Completion`, and every language, C++ included, calls the one that returns a `polyglue::Future`. This code is based on [examples/native-async-statics](../../examples/native-async-statics).

📄 **IDL · Describe a Weather Station That Forecasts Later**

```idl
interface Weather +cpp {
    static async forecast(city: string, days: int32): string;
}
```

🟦 **C++ · Define the Forecast**

```cpp
void app::demo::Weather::forecast(std::string city, std::int32_t days, polyglue::Completion<std::string> completion) {
    if (days <= 0) {
        completion.fail(polyglue::Status::InvalidArgument, "days must be positive");
        return;
    }

    completion.complete(city + ": sunny for " + std::to_string(days) + " days");
}
```

🟦 **C++ · Ask for a Forecast and Wait for It**

```cpp
std::string forecast = app::demo::Weather::forecast("Lisbon", 3).get();
```

### 🛑 Cancellation

`cancel()` on a `polyglue::Future` ends the call at once. Its `get()` then throws with `Status::Cancelled`, and what the implementation answers later is ignored.

📄 **IDL · Describe a Download**

```idl
interface Downloads {
    async fetch(url: string): bytes;
}
```

🟦 **C++ · Start a Download and Cancel It**

```cpp
auto download = downloads->fetch("file.bin");
download.cancel();
```

The implementation reads `completion.cancelled()` while it works.

A [task](#-tasks) needs nothing more: it cancels the call it waits for. Other work that runs without checking asks `completion.onCancel` to run a function when the caller cancels.

🟦 **C++ · Stop the Transfer When the Caller Cancels**

```cpp
class DiskDownloads final : public app::demo::Downloads {
   public:
    void fetch(std::string url, polyglue::Completion<std::vector<std::uint8_t>> completion) override {
        auto transfer = std::make_shared<Transfer>(std::move(url));
        completion.onCancel([transfer] { transfer->stop(); });
        transfer->start(std::move(completion));
    }
};
```

`Transfer` is your class. It completes the call when the file is there.

- The function runs at most once, on the thread that cancels. When the call is already cancelled, it runs at once inside `onCancel`.
- It must not throw or block. Do not hold a lock that the code it reaches also takes.
- Destroying the completion drops a function that did not start. One that started on another thread at that moment still finishes, so capture what it uses by value.
- Only one function waits at a time. A second `onCancel` returns `Status::InvalidState`.

### 🧾 Results

📄 **IDL · Describe a Sign-In That Can Fail**

```idl
enum LoginError { InvalidCredentials = 1 }

interface SignIn {
    login(user: string, password: string): Result<string, LoginError>;
}
```

🟦 **C++ · Sign In and Check for Wrong Credentials**

```cpp
auto outcome = signIn->login("ana", "secret");

if (!outcome.isSuccess() && outcome.error() == app::demo::LoginError::InvalidCredentials) {
    return;
}
```

An implementation returns `polyglue::Result<std::string, LoginError>::success("Ana")` or `::failure(LoginError::InvalidCredentials)`.

A `Result` can also be a parameter, such as `score(points: Result<int32, Fault>): int32`. The C++ method takes a `polyglue::Result<std::int32_t, Fault>`. A record field can hold a `Result` too, such as `points: Result<int32, Fault>`, and the C++ field is the same `polyglue::Result` type. An operation also takes and returns `optional<Result<T, E>>` as `std::optional<polyglue::Result<T, E>>` and `list<Result<T, E>>` as `std::vector<polyglue::Result<T, E>>`, in synchronous and async operations alike.

### 🔌 Interfaces as Values

📄 **IDL · Describe a Store That Returns an Item**

```idl
interface Item { name(): string; }
interface Store { find(id: int32): Item; }
```

🟦 **C++ · Find an Item and Ask Its Name**

```cpp
std::shared_ptr<app::demo::Item> item = store->find(7);
```

The value is a reference to the same implementation. Your own C++ objects come back as the original objects.

An interface with async operations works the same way. The reference has the form that returns a future, and your class has the one with the completion:

📄 **IDL · Describe a Courier and a Dispatcher**

```idl
interface Courier { async deliver(parcels: int32): int32; }
interface Dispatcher { assign(courier: Courier): Courier; }
```

🟦 **C++ · Hand a Courier to the Dispatcher**

```cpp
std::shared_ptr<app::demo::Courier> courier = std::make_shared<CppCourier>();
int32_t delivered = dispatcher->assign(courier)->deliver(3).get();
```

`CppCourier` derives from `Courier`. When the dispatcher returns the courier it received, you get your own object back, whichever language the dispatcher is written in.

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `polyglue::WeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or no value after the last owner has gone.

📄 **IDL · Describe a News Feed That Follows Readers Weakly**

```idl
interface NewsFeed { follow(listener: WeakRef<Listener>): void; }
```

🟦 **C++ · Follow a Reader Without Keeping It Alive**

```cpp
polyglue::WeakRef<app::demo::Listener> weak(listener);
feed->follow(weak);

if (auto alive = weak.lock()) {
    alive->hear("ping").get();
}
```

You can weaken every reference: an object of C++ and one of another language. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value, a `Result` value and a stream item, in synchronous and async operations.

📄 **IDL · Describe a Doorbell That Finds Housemates Weakly**

```idl
interface Doorbell {
    gather(housemates: list<WeakRef<Housemate>>): list<WeakRef<Housemate>>;
    async knock(housemate: WeakRef<Housemate>): WeakRef<Housemate>;
}
```

🟦 **C++ · Keep Only the Housemates That Still Answer**

```cpp
std::vector<polyglue::WeakRef<app::demo::Housemate>> gather(std::vector<polyglue::WeakRef<app::demo::Housemate>> housemates) override {
    std::vector<polyglue::WeakRef<app::demo::Housemate>> present;

    for (auto& housemate : housemates) {
        if (housemate.lock()) {
            present.push_back(std::move(housemate));
        }
    }

    return present;
}
```

🟦 **C++ · Knock and Wait for the Answer**

```cpp
const auto present = doorbell->gather({weakAnna, weakBen});
const auto answered = doorbell->knock(weakAnna).get();
```

An async operation keeps every weak reference it carries until it completes, and each stream item keeps its own until you drop it. Neither keeps a housemate alive.

### 🧬 Inheritance

📄 **IDL · Describe a Dog That Is Also an Animal**

```idl
interface Animal { name(): string; }
interface Dog : Animal { bark(): string; }
```

🟦 **C++ · Treat a Dog as an Animal and Back**

```cpp
std::shared_ptr<app::demo::Animal> animal = dog;
auto again = std::dynamic_pointer_cast<app::demo::Dog>(animal);
```

The base can also come from a module you import, such as a `Stopwatch` that inherits the `Clock` of a domain module. A C++ stopwatch passed or stored as the domain clock still crosses as a stopwatch, so a later cast finds it.

🟦 **C++ · Store a Stopwatch as the Domain Clock**

```cpp
polyglue::ServiceRegistry::set<app::domain::Clock>(std::make_shared<CppStopwatch>());
auto stopwatch = std::dynamic_pointer_cast<repository::Stopwatch>(polyglue::ServiceRegistry::get<app::domain::Clock>());
```

#### 🧬 Inherit an Interface with Async Operations

A class that implements an interface also implements the operations of its base, async ones included.

📄 **IDL · Describe a Foreman Who Is Also a Worker**

```idl
interface Worker {
    async run(n: int32): int32;
}

interface Foreman : Worker {
    async plan(days: int32): string;
    crewSize(): int32;
}
```

🟦 **C++ · Implement a Foreman**

```cpp
class CppForeman final : public app::demo::Foreman {
   public:
    void run(int32_t n, polyglue::Completion<int32_t> completion) override {
        completion.complete(n * 3);
    }

    void plan(int32_t days, polyglue::Completion<std::string> completion) override {
        completion.complete(std::to_string(days) + " days");
    }

    int32_t crewSize() override {
        return 6;
    }
};
```

🟦 **C++ · Run a Foreman as a Worker and Cast It Back**

```cpp
std::shared_ptr<app::demo::Worker> worker = std::make_shared<CppForeman>();
int32_t done = worker->run(4).get();
auto again = std::dynamic_pointer_cast<app::demo::Foreman>(worker);
```

An object stored in the slot of a base keeps its derived interface, so a cast of `polyglue::ServiceRegistry::get<app::demo::Worker>()` finds a stored `CppForeman`. [crew-cpp.cpp](../../examples/native-async-interfaces/crew-cpp.cpp) checks a foreman and a night shift whose base is synchronous.

### 🔁 Overloads

📄 **IDL · Describe a Log That Writes Numbers or Words**

```idl
interface Log {
    write(value: int32): void;
    write(value: string): void;
}
```

🟦 **C++ · Write a Number and Then a Word**

```cpp
log->write(42);
log->write(std::string("ready"));
```

A derived interface can overload an operation it inherits. Both stay callable on the derived class.

📄 **IDL · Describe a Dog With a Formal Name**

```idl
interface Animal {
    name(): string;
}

interface Dog : Animal {
    name(formal: bool): string;
}
```

🟦 **C++ · Implement Both Names of a Dog**

```cpp
class Rex final : public app::demo::Dog {
   public:
    std::string name() override { return "Rex"; }
    std::string name(bool formal) override { return formal ? "Sir Rex" : name(); }
};
```

🟦 **C++ · Read Both Names of a Dog**

```cpp
const std::string name = dog->name();
const std::string formal = dog->name(true);
```

### 🧪 Generic Records

📄 **IDL · Describe a Page of Numbers**

```idl
record Page<T> { items: list<T>; }
specialize Page<int32> as NumberPage;
```

🟦 **C++ · Make a Page of Numbers**

```cpp
app::demo::NumberPage page{{1, 2, 3}};
```

### 📞 Callbacks

📄 **IDL · Describe a Download That Reports Progress**

```idl
callback Progress(done: int64, total: int64): bool;

interface Downloader {
    run(size: int64, progress: Progress): int64;
}
```

🟦 **C++ · Download While Checking the Progress**

```cpp
downloader->run(100, [](int64_t done, int64_t total) { return done < total; });
```

A plain callback parameter is valid only during the call. `@ownership("retained")` lets the implementation keep it.

An async operation takes callbacks too. It keeps a plain callback until the implementation finishes the operation, so the implementation may call it from any thread meanwhile, and a call after that fails with `polyglue::Status::StaleHandle`. A retained callback works as long as the implementation keeps it. An async operation also takes optional callbacks and completes with a callback that the caller owns.

📄 **IDL · Describe a Count That Reports Progress Later**

```idl
interface Downloader {
    async count(size: int64, progress: Progress): int64;
}
```

🟦 **C++ · Report Progress From a Worker Thread**

```cpp
void count(int64_t size, app::demo::Progress progress, polyglue::Completion<int64_t> completion) override {
    workers.emplace_back([size, progress = std::move(progress), completion = std::move(completion)]() mutable {
        int64_t done = 0;

        while (done < size && progress(done + 1, size)) {
            ++done;
        }

        completion.complete(done);
    });
}
```

🟦 **C++ · Count While Checking the Progress**

```cpp
const auto done = downloader->count(4, [](int64_t done, int64_t total) { return done < total; }).get();
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface Downloader {
    async pacing(step: int64): Progress;
}
```

🟦 **C++ · Complete With a Progress Callback**

```cpp
void pacing(int64_t step, polyglue::Completion<app::demo::Progress> completion) override { completion.complete(pacer(step)); }
```

🟦 **C++ · Keep the Progress Callback**

```cpp
const auto pacing = downloader->pacing(2).get();
const bool fits = pacing(1, 3);
```

This comes from [progress-cpp.cpp](../../examples/native-callbacks/progress-cpp.cpp).

A callback can take and return interface references as `std::shared_ptr`. The function may keep a reference it receives after the call.

📄 **IDL · Describe Callbacks That Pass Receipts**

```idl
interface Receipt {
    total(): int64;
}

callback Inspect(receipt: Receipt): bool;

callback Issue(total: int64): Receipt;

interface Downloader {
    audit(total: int64, inspect: Inspect): bool;
    settle(total: int64, issue: Issue): int64;
}
```

🟦 **C++ · Hand a Receipt to the Callback**

```cpp
bool audit(int64_t total, app::demo::Inspect inspect) override { return inspect(std::make_shared<CppReceipt>(total)); }

int64_t settle(int64_t total, app::demo::Issue issue) override { return issue(total)->total(); }
```

🟦 **C++ · Inspect and Issue Receipts**

```cpp
const auto audited = downloader->audit(5, [](std::shared_ptr<app::demo::Receipt> receipt) { return receipt->total() == 5; });
const auto settled = downloader->settle(7, [](int64_t total) { return std::make_shared<CppReceipt>(total * 2); });
```

An operation can return a callback. The caller owns it, so it works after the call and in every copy.

📄 **IDL · Describe a Downloader That Returns a Pacer**

```idl
callback Progress(done: int64, total: int64): bool;

interface Downloader {
    pacer(step: int64): Progress;
}
```

🟦 **C++ · Return a Pacer**

```cpp
app::demo::Progress pacer(int64_t step) override {
    return [step](int64_t done, int64_t total) { return done + step <= total; };
}
```

🟦 **C++ · Call the Returned Pacer Later**

```cpp
const auto pace = downloader->pacer(2);
const auto goesOn = pace(1, 3);
```

An operation can take an optional callback as `std::optional`. A present callback has the lifetime of its parameter, so a scoped one ends with the call and a retained one stays until the implementation drops it.

📄 **IDL · Describe a Download With an Optional Progress Callback**

```idl
interface Downloader {
    maybe(size: int64, progress: optional<Progress>): int64;
    follow(@ownership("retained") progress: optional<Progress>): void;
}
```

🟦 **C++ · Report Progress Only When There Is a Callback**

```cpp
int64_t maybe(int64_t size, std::optional<app::demo::Progress> progress) override {
    if (!progress) {
        return -1;
    }

    int64_t done = 0;

    while (done < size && (*progress)(done + 1, size)) {
        ++done;
    }

    return done;
}
```

🟦 **C++ · Download With and Without Progress**

```cpp
const auto quiet = downloader->maybe(3, std::nullopt);
const auto reported = downloader->maybe(3, [](int64_t done, int64_t) { return done < 2; });
```

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Progress(done: int64, total: int64): bool;
callback Label(value: string): string;
callback Survey(size: int64, progress: Progress): int64;
callback Brand(prefix: string): Label;

interface Downloader {
    survey(size: int64, survey: Survey): int64;
    brand(brand: Brand): string;
}
```

🟦 **C++ · Hand the Survey a Progress Lambda**

```cpp
int64_t survey(int64_t size, app::demo::Survey survey) override {
    return survey(size, [](int64_t done, int64_t total) { return done < total; });
}

std::string brand(app::demo::Brand brand) override {
    const auto label = brand("#");
    return label("a") + label("b");
}
```

🟦 **C++ · Pass a Survey and a Brand**

```cpp
const auto accepted = downloader->survey(4, [](int64_t size, app::demo::Progress progress) {
    int64_t done = 0;

    while (done < size && progress(done + 1, size)) {
        ++done;
    }

    return done;
});
const auto branded = downloader->brand([](std::string prefix) { return [prefix](std::string value) { return prefix + value; }; });
```

Records, lists, optional values and `Result` values can hold callbacks, also in async operations. Whoever reads the value owns its callbacks, so it may keep them and call them later. A value never compares callbacks, so a record that holds one has no `==`.

📄 **IDL · Describe a Task That Holds Its Progress Callbacks**

```idl
callback Progress(done: int64, total: int64): bool;

record Task {
    name: string;
    progress: Progress;
    later: optional<Progress>;
}

enum PaceError {
    Stalled = 1,
}

interface Downloader {
    start(task: Task): int64;
    plan(step: int64): Task;
    tally(progress: list<Progress>): int64;
    paces(count: int64): list<Progress>;
    spare(step: int64): optional<Progress>;
    attempt(step: int64): Result<Progress, PaceError>;
    async lineup(count: int64): list<Progress>;
}
```

🟦 **C++ · Keep a Task and Return Callbacks in Values**

```cpp
int64_t start(app::demo::Task task) override {
    const auto first = task.progress(1, 2) ? 1 : 0;
    const auto later = task.later && (*task.later)(1, 2) ? 1 : 0;
    storedTask = std::move(task);
    return first + later;
}

std::vector<app::demo::Progress> paces(int64_t count) override {
    std::vector<app::demo::Progress> paces;

    for (int64_t step = 1; step <= count; ++step) {
        paces.push_back([step](int64_t done, int64_t total) { return done + step <= total; });
    }

    return paces;
}
```

🟦 **C++ · Pass a Task and Call the Callbacks a Value Holds**

```cpp
downloader->start(app::demo::Task{"fetch", [](int64_t done, int64_t total) { return done < total; }, std::nullopt});
const auto planned = downloader->plan(2);
const auto goesOn = planned.progress(1, 3);
const auto paces = downloader->paces(2);
const auto attempted = downloader->attempt(1);
const auto lineup = downloader->lineup(2).get();
```

A variant case and a map value hold callbacks too, and their reader owns them the same way.

📄 **IDL · Describe a Plan and a Board Paced by Callbacks**

```idl
variant Plan {
    Fixed: int64;
    Paced: Progress;
    Spare: optional<Progress>;
    Many: list<Progress>;
}

interface Downloader {
    chart(plan: Plan): int64;
    route(step: int64): Plan;
    boards(count: int64): map<int64, Progress>;
}
```

🟦 **C++ · Keep a Plan and Return One**

```cpp
int64_t chart(app::demo::Plan plan) override {
    int64_t charted = 0;

    if (const auto* paced = std::get_if<app::demo::Plan::Paced>(&plan.value)) {
        charted = paced->value(1, 2) ? 1 : 0;
    }

    storedPlan = std::move(plan);
    return charted;
}

app::demo::Plan route(int64_t step) override { return app::demo::Plan{app::demo::Plan::Paced{pacer(step)}}; }
```

🟦 **C++ · Pass a Plan and Call the Callback It Holds**

```cpp
downloader->chart(app::demo::Plan{app::demo::Plan::Paced{[](int64_t done, int64_t total) { return done <= total; }}});
const auto routed = downloader->route(2);
const auto* routedPace = std::get_if<app::demo::Plan::Paced>(&routed.value);
const auto goesOn = routedPace != nullptr && routedPace->value(1, 3);
const auto boards = downloader->boards(2);
const auto firstGoesOn = boards.at(1)(2, 3);
```

### ⏳ Async Callbacks

An `async callback` answers later. You pass a function that takes the arguments and a `polyglue::Completion<R>`, and calling the callback returns a `polyglue::Future<R>`. The [IDL feature guide](../idl-feature-guide.md#-async-callbacks) shows a full example in every language.

### 🌊 Streams

📄 **IDL · Describe a Sensor That Streams Readings**

```idl
interface Sensor {
    readings(count: int32): Stream<float64>;
    broken(): Stream<float64>;
}
```

🟦 **C++ · Read Each Value From the Sensor**

```cpp
auto subscription = sensor->readings(10).subscribe();

while (auto value = subscription.next()) {
    std::printf("%f\n", *value);
}
```

`next()` waits for the next value and returns nothing when the stream ends. It asks the producer for one value whenever no earlier request is waiting, so a plain loop needs nothing else. Call `subscription.request(n)` first to let the producer send up to `n` values ahead.

An implementation creates the stream with `create`, which gives a producer and the source to return. `create` takes an optional capacity. It sends values with `producer.send(value)`, usually from a worker thread, and finishes with `producer.end()`.

🟦 **C++ · Send Readings Into the Stream**

```cpp
polyglue::StreamSource<double> readings(int32_t count) override {
    auto [producer, source] = polyglue::StreamSource<double>::create(2);
    workers.emplace_back([count, producer = std::move(producer)]() mutable {
        for (int32_t index = 0; index < count; ++index) {
            producer.send(index * 0.5);
        }

        producer.end();
    });
    return std::move(source);
}
```

A producer that cannot go on ends the stream with `producer.fail(status, message)`. The reader's `next()` then throws a `polyglue::RuntimeError` with that status, and `what()` returns the message.

🟦 **C++ · Fail the Stream With a Message**

```cpp
polyglue::StreamSource<double> broken() override {
    auto [producer, source] = polyglue::StreamSource<double>::create();
    producer.fail(polyglue::Status::ProviderFailed, "The sensor is gone");
    return std::move(source);
}
```

🟦 **C++ · Read the Failure**

```cpp
auto failed = sensor->broken().subscribe();

try {
    while (failed.next()) {
    }
} catch (const polyglue::RuntimeError& error) {
    std::printf("%s\n", error.what());
}
```

An item can also hold interfaces and `DataRef` values inside a record, an optional, a list, a map, a `Result` or a variant. Each item keeps them alive until the reader takes it, so the producer may drop its own right after `send`.

📄 **IDL · Describe a Press That Streams Pages**

```idl
record Page {
    cover: optional<DataRef>;
    chunks: list<DataRef>;
}

interface Press {
    pages(): Stream<Page>;
}
```

🟦 **C++ · Send Pages That Share a Photo**

```cpp
workers.emplace_back([producer = std::move(producer)]() mutable {
    auto photo = polyglue::DataRef::copy(bytes);
    producer.send(app::demo::Page{photo, {photo.slice(1, 2)}});
    producer.end();
});
```

🟦 **C++ · Read the Pages**

```cpp
auto pages = press->pages().subscribe();

while (auto page = pages.next()) {
    std::printf("%zu chunks\n", page->chunks.size());
}
```

This comes from [archive-cpp.cpp](../../examples/native-data-values/archive-cpp.cpp), and [agents-cpp.cpp](../../examples/native-async-references/agents-cpp.cpp) streams teams that hold agents the same way.

Without a worker thread, as in WebAssembly, `send` cannot wait. Offer each value with `producer.offer(value)`, which returns `Status::NotReady` while the reader has not asked for more, and call `producer.watch(ready)` so `ready` runs once when the reader asks again or cancels. [stream-pump.hpp](../../examples/dart/web/cpp/stream-pump.hpp) produces the streams of the Dart Web journal this way.

`next` cannot wait there either. Call `subscription.watch(ready)`, which asks for one value when no earlier request is waiting and runs `ready` once when `next` has an answer.

🟦 **C++ · Read a Stream Without a Thread**

```cpp
// The reader keeps itself alive until the stream ends.
class SensorReader : public std::enable_shared_from_this<SensorReader> {
   public:
    explicit SensorReader(polyglue::StreamSubscription<double> subscription) : subscription(std::move(subscription)) {}

    void read() {
        subscription.watch([self = shared_from_this()] { self->take(); });
    }

   private:
    void take() {
        if (const auto value = subscription.next()) {
            std::printf("%f\n", *value);
            read();
        }
    }

    polyglue::StreamSubscription<double> subscription;
};

std::make_shared<SensorReader>(sensor->readings(10).subscribe())->read();
```

### 🧱 Buffers

📄 **IDL · Describe an Image That Reads and Changes Pixels**

```idl
interface Image {
    checksum(data: DataView): uint32;
    invert(data: MutableDataView): void;
    keep(data: DataRef): void;
}
```

🟦 **C++ · Check and Invert the Pixels**

```cpp
std::vector<std::uint8_t> pixels(4096);
auto sum = image->checksum(pixels);
image->invert(pixels);
image->keep(polyglue::DataRef::copy(pixels));
```

A view is valid only during the call. A `DataRef` is shared and can be kept.

### ✏️ Custom Names

📄 **IDL · Describe a Store With Custom C++ Names**

```idl
@cpp.name("AccountStore")
interface Store {
    @cpp.name("fetchAccount")
    find(id: uint64): string;
}
```

🟦 **C++ · Fetch an Account by Its Custom Names**

```cpp
auto accounts = polyglue::ServiceRegistry::get<app::demo::AccountStore>();
std::string account = accounts->fetchAccount(9);
```

`targets.cpp.naming` changes the case of every name, see [Configuration](../configuration.md#-naming).

## 🚀 Next Steps

- [Getting started](../getting-started.md)
- [IDL feature guide](../idl-feature-guide.md)
- [Call code across languages](../cross-layer-calls.md)
- [External types](../external-types.md) shows how to use the types of your app in the IDL.
- [Build the generated code](../build-integration.md)
- [Configuration](../configuration.md)
- Runnable examples: [examples/native-registry](../../examples/native-registry), [examples/native-async](../../examples/native-async), [examples/native-streams](../../examples/native-streams) and the other `examples/native-*` folders.
