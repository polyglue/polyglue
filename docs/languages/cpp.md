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

💻 **Shell · Generate the C++ Code**

```bash
polyglue generate --config module.yaml --target cpp --output generated/cpp
```

The output folder contains:

- `demo.hpp`: the C++ types and interfaces of the whole module. Include this one.
- `demo/`: one header for each record, enum, interface, callback and collection type, which `demo.hpp` includes.
- `demo.h`: the C layer that every language shares. The C++ header includes it.
- `support/`: the PolyGlue runtime and C++ helpers, with a `CMakeLists.txt`.

Add the support folder to your CMake project and link `polyglue::cpp`.

🛠️ **CMake · Add the Generated Code to Your CMake Project**

```cmake
add_subdirectory(generated/cpp/support polyglue-support)
add_library(app-core STATIC app-core.cpp)
target_include_directories(app-core PRIVATE generated/cpp)
target_link_libraries(app-core PUBLIC polyglue::cpp)
set_target_properties(app-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
```

Each app links the runtime once, even when it uses several modules.

### 📄 Include Only What You Use

A large module takes time to compile. When a source file needs one type, include the header of that type. Each header compiles on its own, because it includes what it needs. Its name is the IDL name in lowercase with hyphens, so `HttpReply` in the module `demo` is in `demo/http-reply.hpp`.

🟦 **C++ · Include One Interface**

```cpp
#include "demo/store.hpp"
```

- All constants of a module are in `demo/constants.hpp`.
- Two interfaces that use each other share one header. The file of the other one still exists and leads to it, so you never need to know which one holds the code.
- With `targets.cpp.include_prefix: app`, the header is `<app/demo/store.hpp>`.

Put only the output folder on the include path, never the `demo` folder itself. A record named `Time` creates `demo/time.h`, which would hide the `time.h` of the system.

### 🛠️ Use the Integration File

Every C and C++ bundle also has a `polyglue-integration.cmake`. Include it and attach the module to your target. It adds the generated sources, the include folders and only the support parts the module needs, so you never list support files yourself. This comes from [examples/native-integration/CMakeLists.txt](../../examples/native-integration/CMakeLists.txt), which CI builds from a bundle moved to another folder.

🛠️ **CMake · Attach the Generated Code With the Integration File**

```cmake
include("${POLYGLUE_INTEGRATION_FILE}")
add_executable(integration-check integration-check.cpp counter.cpp)
polyglue_attach_generated(integration-check)
```

The function is also named after the module, here `polyglue_attach_tally`. When a project uses several modules, include each integration file and call each module's own function. Attaching a module twice changes nothing. When you include several languages of one module, the function takes the ones that fit your target. See [The App Binary](../configuration.md#-the-app-binary). Two bundles whose support differs cannot join one build, and CMake stops with an error.

## 📅 The Runtime

PolyGlue starts its runtime by itself the first time you use it, and it lives until the app ends. You never open or close it. Services, cancellation sources, streams and `DataRef` storage all belong to it.

The C++ API uses C++ types only, such as `polyglue::Status`, `std::span` and `std::string`. The C names stay in the C ABI.

## 🧩 Implement an Interface

Every IDL interface becomes an abstract class. Derive from it.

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

Throw `polyglue::RuntimeError` with a status to report a failure. The caller in any language receives that status. Any other exception becomes `polyglue::Status::ProviderFailed`, and its `what()` becomes the safe message the caller receives with the name of the failing operation. A failed call on a proxy throws `polyglue::RuntimeError` whose `details()` hold the operation, phase and message the other side published, and whose `what()` returns that message. A failed runtime function, such as slicing a `DataRef` past its end, throws the same error with the function name as the operation and `runtime` as the phase.

## 🔌 Static Factories

Mark an interface `+cpp` and declare a `static` operation, and C++ declares it in the generated class for you to define:

🟦 **C++ · Define the Greeter Factory**

```cpp
std::shared_ptr<app::demo::Greeter> app::demo::Greeter::create(std::string prefix) {
    return std::make_shared<CppGreeter>(std::move(prefix));
}
```

Compile the generated `demo.cpp` with your code. It connects the static operations to every other language, which calls `Greeter.create(...)` directly. An interface whose markers do not include `+cpp` is call-only in C++: only the generated proxy can derive from its class. This code comes from [examples/greetings](../../examples/greetings).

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
#include "demo.hpp"

#include <memory>
#include <string>

namespace app {

class CppHttpClient final : public app::demo::HttpClient::Provider {
   public:
    void fetch(std::string url, polyglue::Completion<app::demo::HttpResponse> completion) override {
        // Hand the request to your HTTP stack and complete when the response arrives, from any thread.
        (void)completion.complete(app::demo::HttpResponse{200, "Hello from " + url});
    }
};

}  // namespace app

std::shared_ptr<app::demo::HttpClient> app::demo::HttpClient::create() {
    return HttpClient::wrap(std::make_shared<app::CppHttpClient>());
}

std::shared_ptr<app::demo::HttpClient> app::demo::HttpClient::shared() {
    static const auto instance = HttpClient::wrap(std::make_shared<app::CppHttpClient>());
    return instance;
}
```

`shared()` keeps one client in a function-local static, which C++ creates once and safely from any thread. `wrap` binds the provider once, so every language reaches the same client.

🟦 **C++ · Fetch a Page With the Shared Client**

```cpp
auto client = app::demo::HttpClient::shared();
const auto response = client->fetch("https://example.com").get();
```

`get()` blocks the calling thread until the response arrives. In a C++ coroutine, `co_await client->fetch(url)` waits without blocking the thread.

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

Other languages call your implementation from their own threads, so protect its data with your own lock. After the data changes, call `notify<I>()` outside the lock.

🟦 **C++ · Tell Observers the Store Changed**

```cpp
polyglue::ServiceRegistry::notify<app::demo::Store>();
```

`observe<I>(handler)` calls the handler after every set, clear and notify of the slot. It runs on the thread that made the change, never twice at the same time, and several changes can arrive as one call. Read the new data through the service's operations. Keep the returned `polyglue::ServiceObservation` alive while you want signals. Destroying it or calling `close()` stops them.

🟦 **C++ · Print the Count Whenever the Store Changes**

```cpp
auto observation = polyglue::ServiceRegistry::observe<app::demo::Store>([store] {
    if (polyglue::ServiceRegistry::contains<app::demo::Store>()) {
        std::printf("%d items\n", store->count());
    }
});
```

`close(timeout)` detaches C++ from the app binary, together with C. It clears the services they set, ends their observations and waits until the other languages release their objects. Every reference C++ still holds then fails with `ClosedAttachment`, and the next use attaches C++ again. Most programs never call it, because the process ends. [Detach a Language](../threading.md#-detach-a-language) explains when to use it.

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
| `timestamp` | `polyglue::Timestamp` (microseconds since 1970) |
| `duration` | `std::chrono::nanoseconds` |
| `uuid` | `polyglue::Uuid`, 16 bytes in network order with `parse` and `string` for the canonical text form |
| `Result<T, E>` | `polyglue::Result<T, E>` |
| record | `struct` |
| enum | `enum class` with the declared values |
| flags | a class with `|`, `&`, `^`, `~` and `fromBits` |
| variant | a struct with a `std::variant` member named `value` |
| interface | `std::shared_ptr<Interface>` |
| callback | `std::function` |
| `Stream<T>` | `polyglue::StreamSource` |
| `DataView`, `MutableDataView` | `std::span<const std::uint8_t>`, `std::span<std::uint8_t>` |
| `DataRef` | `polyglue::DataRef` |
| `CancellationToken` | `polyglue::CancellationToken` |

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
app::demo::Settings settings(true);
settings.retries = 5;
```

A record without defaults is a plain aggregate, such as `Point{1, 2}`. With defaults, the constructor takes the fields without a default first.

Two records are equal with `==` when every field is equal. Lists, maps, optionals, results and variants compare their contents. Every NaN equals every other NaN, and `0.0` differs from `-0.0`, so a record always equals its own copy. A record that holds an interface, a callback, a `DataRef` or a `WeakRef`, at any depth, has no `==`, because those fields are references, not values. Records have no `std::hash`, because their fields can change.

🟦 **C++ · Compare Two Settings**

```cpp
app::demo::Settings first(true);
app::demo::Settings second(true);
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
}
```

🟦 **C++ · Ask the Calendar About a Date**

```cpp
using namespace std::chrono;
polyglue::Timestamp when = calendar->next(year{2026} / November / 30);
```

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

### ⏳ Async Operations

📄 **IDL · Describe a Photo Loader That Loads Later**

```idl
interface PhotoLoader {
    async load(id: int32): string;
}
```

Callers receive a `polyglue::Future<T>`. Call `get()` to wait, or `co_await` it in a coroutine.

🟦 **C++ · Load a Photo and Wait for It**

```cpp
std::string photo = photos->load(7).get();
```

An async implementation derives from the nested `Provider` class. It receives a `Completion` and completes it once, from any thread.

🟦 **C++ · Implement the Photo Loader on Disk**

```cpp
class DiskPhotoLoader final : public app::demo::PhotoLoader::Provider {
   public:
    void load(int32_t id, polyglue::Completion<std::string> completion) override {
        workers.submit([id, completion = std::move(completion)]() mutable {
            completion.complete("photo-" + std::to_string(id) + ".jpg");
        });
    }
};
```

`completion.fail(status)` reports a failure. PolyGlue never starts a thread for you: run blocking work on your own executor.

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
class NightCrew final : public app::demo::Crew::Provider {
   public:
    void gather(std::vector<std::shared_ptr<app::demo::Agent>> members, polyglue::Completion<std::vector<std::shared_ptr<app::demo::Agent>>> completion) override {
        (void)completion.complete(std::move(members));
    }

    void form(app::demo::Team team, polyglue::Completion<app::demo::Team> completion) override {
        (void)completion.complete(std::move(team));
    }
};
```

### ⏳ Static Async Operations

A `static async` operation of a `+cpp` interface has two declarations. You define the one that takes a `Completion`, and every language, C++ included, calls the one that returns a `polyglue::Future`. This code is based on [examples/native-async-statics](../../examples/native-async-statics).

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
        (void)completion.fail(polyglue::Status::InvalidArgument, "days must be positive");
        return;
    }

    (void)completion.complete(city + ": sunny for " + std::to_string(days) + " days");
}
```

🟦 **C++ · Ask for a Forecast and Wait for It**

```cpp
std::string forecast = app::demo::Weather::forecast("Lisbon", 3).get();
```

Compile the generated `demo.cpp` with your code, as for any static operation.

### 🛑 Cancellation

📄 **IDL · Describe a Download You Can Cancel**

```idl
interface Downloads {
    async fetch(url: string, cancel: CancellationToken): bytes;
}
```

🟦 **C++ · Start a Download and Cancel It**

```cpp
polyglue::CancellationSource source;
auto download = downloads->fetch("file.bin", source.token());
source.cancel();
```

The implementation checks `cancel.requested()` while it works.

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

An interface with async operations is always reached through a proxy, because your implementation completes through `Completion` while callers get futures. Wrap your implementation once with `wrap` to get a reference that crosses as it:

📄 **IDL · Describe a Courier and a Dispatcher**

```idl
interface Courier { async deliver(parcels: int32): int32; }
interface Dispatcher { assign(courier: Courier): Courier; }
```

🟦 **C++ · Hand a Courier to the Dispatcher**

```cpp
std::shared_ptr<app::demo::Courier> courier = app::demo::Courier::wrap(std::make_shared<CppCourier>());
int32_t delivered = dispatcher->assign(courier)->deliver(3).get();
```

`CppCourier` derives from `Courier::Provider`. The same implementation comes back as a proxy over it, so it is never registered twice.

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

You can weaken a reference that crosses as an implementation, such as one from another language or one made with `wrap`. A C++ object of an interface without async operations stays a plain C++ object, so weakening it fails with `InvalidArgument`. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value, a `Result` value and a stream item, in synchronous and async operations.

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
auto again = app::demo::Dog::cast(animal);
```

The base can also come from a module you import, such as a `Stopwatch` that inherits the `Clock` of a domain module. A C++ stopwatch passed or stored as the domain clock still crosses as a stopwatch, so a later `cast` finds it.

🟦 **C++ · Store a Stopwatch as the Domain Clock**

```cpp
polyglue::ServiceRegistry::set<app::domain::Clock>(std::make_shared<CppStopwatch>());
auto stopwatch = repository::Stopwatch::cast(polyglue::ServiceRegistry::get<app::domain::Clock>());
```

#### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too. Its `Provider` extends the `Provider` of an async base, or the class of a synchronous base, so one provider answers every inherited operation.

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

🟦 **C++ · Provide a Foreman**

```cpp
class CppForeman final : public app::demo::Foreman::Provider {
   public:
    void run(int32_t n, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(n * 3);
    }

    void plan(int32_t days, polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::to_string(days) + " days");
    }

    int32_t crewSize() override {
        return 6;
    }
};
```

🟦 **C++ · Run a Foreman as a Worker and Cast It Back**

```cpp
auto foreman = app::demo::Foreman::wrap(std::make_shared<CppForeman>());
std::shared_ptr<app::demo::Worker> worker = foreman;
int32_t done = worker->run(4).get();
auto again = app::demo::Foreman::cast(worker);
```

A provider stored in the slot of a base binds as its most derived interface, so `Foreman::cast(polyglue::ServiceRegistry::get<app::demo::Worker>())` finds a stored `CppForeman`. [crew-cpp.cpp](../../examples/native-async-interfaces/crew-cpp.cpp) checks a foreman and a night shift whose base is synchronous.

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

A plain callback parameter is valid only during the call. `@ownership("retained")` lets the implementation keep it, and `@ownership("one-shot")` lets it call it once during the call.

An async operation takes callbacks too. It keeps a plain callback until the implementation finishes the operation, so the implementation may call it from any thread meanwhile, and a call after that fails with `polyglue::Status::StaleHandle`. A retained callback works as long as the implementation keeps it. A one-shot callback works once until the operation completes. An async operation also takes optional callbacks and completes with a callback that the caller owns.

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

        (void)completion.complete(done);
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
void pacing(int64_t step, polyglue::Completion<app::demo::Progress> completion) override { (void)completion.complete(pacer(step)); }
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

A synchronous operation can take an optional callback as `std::optional`. A present callback has the lifetime of its parameter, so a scoped one ends with the call and a retained one stays until the implementation drops it.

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
using Readings = decltype(std::declval<app::demo::Sensor&>().readings(0));

Readings readings(int32_t count) override {
    auto [producer, source] = Readings::create(2);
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
Readings broken() override {
    auto [producer, source] = Readings::create();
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
    using Subscription = decltype(std::declval<app::demo::Sensor&>().readings(0).subscribe());

    explicit SensorReader(Subscription subscription) : subscription(std::move(subscription)) {}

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

    Subscription subscription;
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

The C++ code uses `AccountStore` and `fetchAccount`. `targets.cpp.naming` changes the case of every name, see [Configuration](../configuration.md#-naming).

## 🚀 Next Steps

- [Getting started](../getting-started.md)
- [IDL feature guide](../idl-feature-guide.md)
- [Call code across languages](../cross-layer-calls.md)
- [Configuration](../configuration.md)
- Runnable examples: [examples/native-registry](../../examples/native-registry), [examples/native-async](../../examples/native-async), [examples/native-streams](../../examples/native-streams) and the other `examples/native-*` folders.
