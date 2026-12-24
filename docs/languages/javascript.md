# 🟨 PolyGlue for JavaScript and TypeScript

PolyGlue lets JavaScript and C++ call each other in the same web page or Node process. You describe your types and interfaces once in IDL. PolyGlue writes a JavaScript module with TypeScript declarations and a small C++ adapter. You compile your C++ code and the adapter to WebAssembly with Emscripten. JavaScript then calls C++ objects as if they were JavaScript objects, and C++ calls JavaScript objects as if they were C++ objects. Every call is synchronous and every value is checked at the boundary.

## 🛠️ Generate and Build

This page uses one small module called `messages`. It starts with four files.

📁 **Folder · Lay Out the Project Folder**

```text
messages/
  module.yaml
  messages.idl
  store.cpp
  CMakeLists.txt
```

The IDL describes two records and one interface.

📄 **IDL · Describe a Message Header**

```idl
record Header {
    text: string;
    active: bool;
}

record Packet {
    payload: bytes;
    header: Header;
}

interface Store {
    echo(input: Packet): Packet;
    text(input: string): string;
    binary(input: bytes): bytes;
    length(input: string): uint64;
}
```

The module YAML declares two targets. The `wasm` target writes the JavaScript side. The `cpp` target writes the C++ classes your C++ code implements and calls.

📄 **YAML · Declare the Messages Module**

```yaml
module:
  name: messages
sources: [messages.idl]
targets:
  cpp: {}
  wasm: {}
```

Generate both targets.

💻 **Shell · Generate the Code**

```bash
uv run --locked polyglue generate --config messages/module.yaml
```

PolyGlue writes `messages/generated/wasm` and `messages/generated/cpp`. These are the files you use.

| File | What it is |
| --- | --- |
| `generated/wasm/messages.mjs` | The JavaScript module you import. |
| `generated/wasm/messages.d.mts` | The TypeScript declarations for that module. |
| `generated/wasm/messages-wasm.cpp` | The adapter you compile into your WebAssembly module. |
| `generated/wasm/support/` | Runtime sources for C++ and the JavaScript helpers the module imports. |
| `generated/cpp/messages.hpp` | The C++ classes, such as `messages::Store`. |

Install Emscripten and activate it in your shell. PolyGlue CI uses Emscripten 7.0.1 and Node.js 26. The CMake project adds the support runtime, compiles your code with the adapter and builds an ES module.

🛠️ **CMake · Add the Generated Code to the WebAssembly Build**

```cmake
cmake_minimum_required(VERSION 3.25)
project(Messages LANGUAGES C CXX)

set(bundle "${CMAKE_CURRENT_SOURCE_DIR}/generated/wasm")
add_subdirectory("${bundle}/support" support)
include("${bundle}/support/wasm/wasm-target.cmake")

add_executable(messages-wasm store.cpp "${bundle}/messages-wasm.cpp")
target_include_directories(messages-wasm PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/generated/cpp" "${bundle}")
target_link_libraries(messages-wasm PRIVATE polyglue::wasm)
target_link_options(messages-wasm PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
# The app binary is named once in the module YAML, by default the module name with _native.
set_target_properties(messages-wasm PROPERTIES OUTPUT_NAME messages_native SUFFIX ".mjs" RUNTIME_OUTPUT_DIRECTORY "${bundle}")
```

Keep the link options as shown. The generated module needs the factory function, `HEAPU8`, `_malloc` and `_free`. Then build.

💻 **Shell · Build the WebAssembly Module**

```bash
cd messages
emcmake cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

The build writes the app binary, `messages_native.wasm`, and its Emscripten loader, `messages_native.mjs`, next to the generated module in `generated/wasm`.

## 🌐 Load the Module

Every module of an app compiles into one app binary. Call `await PolyGlue.load()` once when the app starts, before any other PolyGlue call. It imports the Emscripten loader next to the binary, starts the WebAssembly module and checks the bridge version. Each module checks on its first call that the binary was compiled from the same IDL, and a mismatch throws a `PolyGlueError`.

🟨 **JavaScript · Load the Module and Get the Store**

```js
import { PolyGlue, ServiceRegistry, Store } from "./generated/wasm/messages.mjs";

await PolyGlue.load();
const store = ServiceRegistry.get(Store);
```

- The default location is the binary next to the generated module. Pass another one as a string or `URL`, such as `await PolyGlue.load(new URL("./app/messages_native.wasm", import.meta.url))`. A relative location resolves against the folder of the generated module. The Emscripten loader must be next to the binary, so a `blob:` or `data:` location fails with `PolyGlueStatus.MissingBinary`.
- The second argument passes Emscripten module settings such as `print`. The `polyglue` settings belong to the bridge and are rejected.
- Await the promise to show progress and handle a failure before the app starts. A missing binary rejects with `PolyGlueStatus.MissingBinary` and names the file, and a failed load can be retried.
- Loading the same binary again returns the same promise. Another location rejects with `PolyGlueStatus.InvalidState`, and support code of another PolyGlue version rejects with `PolyGlueStatus.IncompatibleAbi`.
- A call before the load throws `PolyGlueStatus.NotReady`: "PolyGlue is not loaded. Call await PolyGlue.load() before using module messages".

Save this code as `messages/main.mjs`. In Node, run it with `node main.mjs` from the `messages` folder.

In a browser, serve these files from the same origin and run the same code from a module script:

- `generated/wasm/messages.mjs`
- every `.mjs` file in `generated/wasm/support/wasm/`
- `generated/wasm/messages_native.mjs`
- `generated/wasm/messages_native.wasm`, with the content type `application/wasm`

The generated module imports its helpers from `./support/wasm/`, so keep that folder next to it.

TypeScript reads the types from `messages.d.mts` when you import `messages.mjs`. CI checks them with `tsc --strict --target ES2022 --module NodeNext`.

🟨 **TypeScript · Load the Module and Get Typed Text Back**

```ts
import { PolyGlue, ServiceRegistry, Store } from "./generated/wasm/messages.mjs";

await PolyGlue.load();
const reply: string = ServiceRegistry.get(Store).text("hello");
```

## 📦 npm Packages

Add a `javascript` block to get an npm package that your app imports by name. Add a `typescript` block too, and the package holds the TypeScript declarations.

📄 **YAML · Name the Package**

```yaml
targets:
  cpp: {}
  wasm: {}
  javascript: {module: "@app/messages"}
  typescript: {}
```

PolyGlue writes the package to `generated/javascript`: `package.json`, the JavaScript module, its declarations and the helpers it imports. `generated/wasm` then holds only the C++ files you compile. The package name is the module name in kebab-case when you leave `module` out, and the package version is the `version` of the module YAML.

💻 **Shell · Install the Package in Your App**

```bash
npm install --install-links ./messages/generated/javascript
```

The `--install-links` option copies the package into `node_modules`. Without it, npm creates a link, and Node.js then does not find the packages of other modules that this one imports.

🟨 **JavaScript · Import the Package by Name**

```js
import { PolyGlue, ServiceRegistry, Store } from "@app/messages";

await PolyGlue.load(new URL("./messages_native.wasm", import.meta.url));
const store = ServiceRegistry.get(Store);
```

Pass `PolyGlue.load` the place of the app binary, because the default place is inside the package folder. The import works in Node.js and with every bundler that reads the `exports` of a package. A page without a bundler names the file in an import map.

🌐 **HTML · Use the Package Without a Bundler**

```html
<script type="importmap">
  { "imports": { "@app/messages": "/node_modules/@app/messages/messages.mjs" } }
</script>
```

- A module that declares only `typescript` gets a package in `generated/typescript`, with the declarations and the JavaScript they describe.
- To publish two packages, one for JavaScript and one for TypeScript, set `targets.typescript.implementation_source` to `typescript` and give each package its own name.

## 🧩 Implement and Call an Interface

An object that implements an interface is a provider. Setting it as a service lets every layer call it. Getting a service gives you an object whose calls reach the provider in whichever language it lives.

### 🔌 JavaScript Calls C++

An interface marked `+cpp` is implemented in C++, and JavaScript calls its static operations on the exported type. This comes from [examples/greetings](../../examples/greetings).

📄 **IDL · Describe a Greeter Made in C++**

```idl
/// The greeter is implemented in C++ and called from every language.
interface Greeter +cpp {
    static create(prefix: string): Greeter;
    greet(name: string): Greeting;
}
```

Implement the generated C++ class and its static factory.

🟦 **C++ · Implement the Greeter**

```cpp
#include <greetings.hpp>
#include <memory>
#include <string>
#include <utility>

namespace app::greetings {

class CppGreeter final : public Greeter {
   public:
    explicit CppGreeter(std::string prefix) : storedPrefix(std::move(prefix)) {}

    Greeting greet(std::string name) override {
        ++storedCount;
        return {storedPrefix + ", " + name, storedCount};
    }

   private:
    std::string storedPrefix;
    int32_t storedCount = 0;
};

}  // namespace app::greetings

std::shared_ptr<app::greetings::Greeter> app::greetings::Greeter::create(std::string prefix) {
    return std::make_shared<CppGreeter>(std::move(prefix));
}
```

For one object the whole app shares, add `static shared(): Greeter;` and keep the instance in a function-local static, which C++ creates once and safely from any thread. Nothing has to put a C++ implementation in a service slot by hand.

In JavaScript, call the factory and use the object. This comes from [interop-check.mjs](../../examples/wasm/greetings/interop-check.mjs).

🟨 **JavaScript · Create a Greeter and Greet Someone**

```js
const greeter = Greeter.create("Hello");
console.log(greeter.greet("Ana").text);
```

### 🔌 C++ Calls JavaScript

Implement the interface as a plain JavaScript object and set it as the service.

🟨 **JavaScript · Implement the Store in JavaScript**

```js
ServiceRegistry.set(Store, {
    echo: (input) => input,
    text: (input) => input.toUpperCase(),
    binary: (input) => input,
    length: (input) => BigInt(new TextEncoder().encode(input).length),
});
```

Export a second C++ function that gets the service and calls it.

🟦 **C++ · Check the JavaScript Store From C++**

```cpp
#include <emscripten/emscripten.h>
#include <polyglue/service-registry.hpp>
#include <polyglue/status.hpp>
#include <polyglue/status-guard.hpp>

#include "messages.hpp"

class StoreCheck {
   public:
    static polyglue::Status verify() {
        return polyglue::StatusGuard::run([] { return polyglue::ServiceRegistry::get<messages::Store>()->text("hello") == "HELLO" ? polyglue::Status::Ok : polyglue::Status::InternalError; });
    }
};

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status use_javascript_store() {
    return StoreCheck::verify();
}
```

🟨 **JavaScript · Run the Check From JavaScript**

```js
console.log(wasm._use_javascript_store() === 0);
```

### ♻️ Release Native References

An object that a PolyGlue call gives you, such as a C++ object from a factory or the object `ServiceRegistry.get` returns, holds a reference to native code. You do not need to free it. When your code no longer uses the object, the garbage collector collects it and PolyGlue releases the native reference.

Call `release()` only when the object holds something heavy, such as a camera, an open file or a network connection, and you want it freed now instead of whenever the garbage collector runs. This uses the C++ `Greeter` from [Static factories and interface values](#-static-factories-and-interface-values).

🟨 **JavaScript · Release a Greeter Right Away**

```js
const greeter = Greeter.create("Hello");
greeter.greet("Ana");
greeter.release();
```

After `release()`, a call through that object throws `PolyGlueError` whose `status` is `PolyGlueStatus.StaleHandle`. Calling `release()` again does nothing. `ServiceRegistry.clear(Store)` empties the slot and releases the JavaScript provider.

The full code that CI runs in Node and Chromium is in [examples/wasm/values](../../examples/wasm/values) and [examples/native-values](../../examples/native-values).

## 🗂️ Set and Use Services

Every interface has one service slot for the whole app. Each interface is also a class with the same name, such as `Store`, and the class names the slot. `ServiceRegistry` reaches the slots, and every module of the app shares them.

🟨 **JavaScript · Set the Store and Use It**

```js
ServiceRegistry.set(Store, {
    echo: (input) => input,
    text: (input) => input.toUpperCase(),
    binary: (input) => input,
    length: (input) => BigInt(new TextEncoder().encode(input).length),
});

const service = ServiceRegistry.get(Store);
const reply = service.text("hello");
```

`get` returns an object that reaches the implementation in the slot at the time of each call, in whatever language it lives. A call made while the slot is empty throws `PolyGlueError` whose `status` is `PolyGlueStatus.MissingService`. Every failed call's `PolyGlueError` also has `details`, the failing operation, phase and safe message the other side published, or `null`, and its `message` is that safe message. When a JavaScript implementation throws, the caller receives the error's `message`. The last set wins, `clear` empties the slot and never brings back an earlier implementation, and `contains` tells you whether the slot holds an implementation right now.

After the data of your implementation changes, call `ServiceRegistry.notify(Store)`. `observe` calls your listener in a microtask after every set, clear and notify, never inside the call that made the change.

🟨 **JavaScript · Print Whether the Store Is Set After Each Change**

```js
const observation = ServiceRegistry.observe(Store, () => console.log(ServiceRegistry.contains(Store)));
observation.close();
```

In TypeScript, `set`, `get` and `observe` are typed by the class. The full example is [interop-check.mjs](../../examples/wasm/interop-check.mjs). [Call code across languages](../cross-layer-calls.md#-service-slots) shows services in every language, and [examples/player](../../examples/player) implements a media player with the browser audio element that C++ controls.

## ✏️ Named Implementations

Name your JavaScript class in the IDL, and PolyGlue creates it the first time native code calls the service. You never call `set` for it.

📄 **IDL · Name the JavaScript Clock**

```idl
@javascript.implementation("JsClock")
interface Clock +js {
    now(): int64;
}
```

📄 **YAML · Name the File That Exports the Clock**

```yaml
targets:
  wasm:
    implementations: ./tasks-implementations.mjs
```

🟨 **JavaScript · Implement the Clock**

```js
export class JsClock {
    now() {
        return BigInt(Date.now());
    }
}
```

🟦 **C++ · Call the Clock Before Any JavaScript Runs**

```cpp
auto now = polyglue::ServiceRegistry::get<app::tasks::Clock>()->now();
```

The generated JavaScript imports the module as you wrote it, so a relative path starts from the generated file, and a package name works too. The module may import the generated module back. The class needs a constructor without arguments.

The app imports the generated module and awaits `PolyGlue.load()` before native code calls the service. A call before the import fails with `NotReady` and says so. A module that does not export the class fails with `MissingService` and names the class. A constructor that throws fails the call with `ProviderFailed` and its message, and the class is not created again. [interop-check.mjs](../../examples/wasm/tasks/interop-check.mjs) checks all of this.

## 🔢 Types

| IDL type | TypeScript type |
| --- | --- |
| `bool` | `boolean` |
| `int8`, `int16`, `int32`, `uint8`, `uint16`, `uint32` | `number` |
| `int64`, `uint64` | `bigint` |
| `float32`, `float64` | `number` |
| `string` | `string` |
| `bytes` | `Uint8Array` |
| `enum Availability` | `Availability` |
| `flags Sharing` | `Sharing` |
| `record Settings` | `Settings` class |
| `optional<T>` | `T \| null` |
| `array<bool>` | `Uint8Array` with elements 0 or 1 |
| `array<int8>`, `array<int16>`, `array<int32>`, `array<int64>` | `Int8Array`, `Int16Array`, `Int32Array`, `BigInt64Array` |
| `array<uint8>`, `array<uint16>`, `array<uint32>`, `array<uint64>` | `Uint8Array`, `Uint16Array`, `Uint32Array`, `BigUint64Array` |
| `array<float32>`, `array<float64>` | `Float32Array`, `Float64Array` |
| `list<T>` | `ReadonlyArray<T>` |
| `set<K>` | `ReadonlySet<K>`, given as a `Set` |
| `map<K, V>` | `ReadonlyMap<K, V>`, given as a `Map` |
| `Result<T, E>` | `{ ok: true; value: T } \| { ok: false; error: E }` |
| `variant Shape` | `{ tag: "Circle"; value: number } \| ...` |
| `date` | `PolyGlueDate` |
| `timestamp` | `bigint` of UTC microseconds |
| `duration` | `bigint` of nanoseconds |
| `uuid` | `string` in canonical lowercase form, such as `"123e4567-e89b-12d3-a456-426614174000"`. Any other spelling fails with a `TypeError`. |
| `interface Store` | `Store` |
| `DataView`, `MutableDataView`, `DataRef` | `PolyGlueData` |
| `void` | `void` |

Integers are exact. A 64-bit value must be a `bigint`, and a smaller integer must be a whole `number` in range. A wrong type throws a `TypeError` and an out-of-range value throws a `RangeError`. A `float32` value is rounded to the nearest float32, and a finite value too large for float32 is rejected.

Type names use PascalCase and fields, methods and parameters use camelCase. For example, `record user_profile { display_name: string; }` becomes `UserProfile` with the field `displayName`.

## ✨ Features

### 📦 Records and Field Defaults

A record becomes an immutable JavaScript class.

📄 **IDL · Describe Settings With a Default Retry Count**

```idl
record Settings {
    name: string;
    retries: int32 = 3;
    note: optional<string>;
}
```

🟨 **TypeScript · Create Basic and Custom Settings**

```ts
const basic = new Settings("main");
const custom = new Settings("main", { retries: 5, note: "nightly" });
console.log(basic.retries, basic.note);
```

Pass required fields without a default as arguments in IDL order. Pass fields with a default and optional fields in the options object. An omitted field takes its default, or `null` if it is optional without a default. Records are frozen, and a call accepts only instances of the generated class.

Compare two records by content with `equals()`, and use `hashCode()` to build your own keys. Lists, maps, sets, optionals and results compare their contents. Every NaN equals every other NaN and `0` differs from `-0`, as `Object.is` does. Equal records always have the same hash. A record that holds an interface, a callback or a `PolyGlueData`, at any depth, has no `equals()`, because those fields are references, not values. A record field cannot be named `equals` or `hashCode`.

🟨 **TypeScript · Compare Two Settings**

```ts
const same = new Settings("main").equals(new Settings("main", { retries: 3 }));
const key = new Settings("main").hashCode();
```

### 🔤 Text and Bytes

`string` is a JavaScript string and `bytes` is a `Uint8Array`.

📄 **IDL · Describe a Store That Echoes Text and Bytes**

```idl
interface Store {
    text(input: string): string;
    binary(input: bytes): bytes;
}
```

🟨 **TypeScript · Send Text and Bytes and Get Them Back**

```ts
const text: string = store.text("héllo 💡");
const bytes: Uint8Array = store.binary(new Uint8Array([1, 2, 3]));
```

Every call copies the values, and every returned `Uint8Array` is new. A string with an unpaired surrogate is rejected with the status `PolyGlueStatus.InvalidArgument`.

### 🏷️ Enums

An enum becomes a frozen object with one constant per case and a TypeScript type of the same name.

📄 **IDL · Describe Whether Someone Is Busy or Idle**

```idl
enum Availability { Idle = 0, Busy = 1 }

interface Store {
    availability(input: Availability): Availability;
}
```

🟨 **TypeScript · Send an Availability and Read One From a Number**

```ts
const current: Availability = store.availability(Availability.Busy);
const parsed: Availability = Availability.fromRawValue(1);
```

Use `fromRawValue` to turn a plain number into an `Availability`. An unknown value throws a `RangeError`.

### 🚩 Flags

A flags type becomes a checked number mask with one constant per flag.

📄 **IDL · Describe Read and Write Sharing Rights**

```idl
flags Sharing { Read = 1, Write = 2 }

interface Store {
    sharing(input: Sharing): Sharing;
}
```

🟨 **TypeScript · Combine Sharing Rights and Send Them**

```ts
const both: Sharing = Sharing.combine(Sharing.Read, Sharing.Write);
const none: Sharing = Sharing.fromBits(0);
const granted = store.sharing(both);
const canWrite = (granted & Sharing.Write) !== 0;
```

Build masks with `combine` or `fromBits`. A bit that the IDL does not declare throws a `RangeError`.

### ❔ Optionals

`optional<T>` becomes `T | null`.

📄 **IDL · Describe a Store That May Find a Number**

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

🟨 **TypeScript · Look Up a Present and a Missing Key**

```ts
const hit: number | null = store.find("alpha");
const miss: number | null = store.find(null);
```

Pass `null` explicitly for a missing value. Leaving the argument out or passing `undefined` is an error.

### 📋 Arrays

`array<T>` becomes the typed array for its element type.

📄 **IDL · Describe a Store That Sums Numbers**

```idl
interface Store {
    sum(values: array<int32>): array<int32>;
}
```

🟨 **TypeScript · Send Numbers and Get the Sums**

```ts
const result: Int32Array = store.sum(new Int32Array([1, 2, 3]));
```

The typed array must match the element type exactly, so `Uint32Array` is rejected where `Int32Array` is expected. Values are copied in both directions, and detached or shared buffers are rejected.

### 📋 Lists

A list of scalars, strings or bytes becomes a plain JavaScript array.

📄 **IDL · Describe a Store That Adds and Echoes Lists**

```idl
interface Store {
    total(values: list<int64>): int64;
    names(values: list<string>): list<string>;
    blobs(values: list<bytes>): list<bytes>;
}
```

🟨 **TypeScript · Send Lists of Numbers, Names and Bytes**

```ts
const sum: bigint = store.total([1n, 2n, 3n]);
const names: ReadonlyArray<string> = store.names(["a", "", "a"]);
const blobs: ReadonlyArray<Uint8Array> = store.blobs([new Uint8Array([0, 255])]);
```

Lists keep order, duplicates and empty elements. Every element is checked and copied, so changing a returned list does not change anything on the other side.

A list of enums or flags holds their values. An element that the IDL does not declare fails with `PolyGlueError` whose `status` is `PolyGlueStatus.InvalidArgument` when you pass it, and `PolyGlueStatus.InvalidDescriptor` when the other language returns it.

🟨 **TypeScript · Send a List of Availabilities**

```ts
const availabilities: ReadonlyArray<Availability> = account.availabilities([Availability.On, Availability.Auto]);
```

A list can also hold records, variants, optional elements and inner lists. A record keeps its lists private and hands out a copy, so changing an array you got from a record changes nothing in the record.

📄 **IDL · Describe a Book With Tags and Ratings**

```idl
record Book {
    title: string;
    tags: set<string>;
    ratings: map<string, int32>;
}

record Shelf {
    label: string;
    books: list<Book>;
    slots: list<optional<int32>>;
    grid: list<list<int32>>;
}
```

🟨 **TypeScript · Arrange a Shelf of Books**

```ts
const shelf = new Shelf("top", [new Book("Dune", new Set(["sf"]), new Map([["ana", 5]]))], [1, null], [[1, 2], [3]]);
const arranged: Shelf = bookshelf.arrange(shelf);
const first: Book | undefined = arranged.books[0];
```

A list of interface references crosses as an argument or result of a synchronous operation and inside a record, an optional or a result. Each element is a proxy or a JavaScript object, and a JavaScript implementation can return a reference it received, even several times, and keep using it afterwards. This code comes from [examples/wasm/advanced](../../examples/wasm/advanced).

📄 **IDL · Describe a Pack of Dogs**

```idl
record Pack {
    dogs: list<Dog>;
    spare: optional<list<Dog>>;
    picked: Result<list<Dog>, Refusal>;
}

interface Walker +js {
    gather(pack: Pack): Pack;
}
```

🟨 **TypeScript · Regroup a Pack and Gather One in JavaScript**

```ts
const local: Dog = { name: () => "Bo", legs: () => 4, bark: () => "yip" };
const regrouped: Pack = keeper.regroup(new Pack([local], { ok: false, error: Refusal.Closed }));
const walker: Walker = { gather: (pack) => new Pack([local, ...pack.dogs], { ok: true, value: pack.dogs.slice().reverse() }, { spare: pack.dogs }) };
```

A list of records that hold interface references, and a map whose values hold them, cross the same way.

### 🗺️ Sets and Maps

A `set<K>` is a JavaScript `Set` and a `map<K, V>` is a JavaScript `Map`. Keys are `bool`, integers, `string` or enums, so JavaScript compares them exactly: 64-bit keys are `bigint`, and strings are not normalized, so `"é"` and `"e\u0301"` are two keys. Pass a real `Set` or `Map`, because an array or a plain object throws a `TypeError`.

📄 **IDL · Describe a Bookshelf That Merges and Indexes**

```idl
interface Bookshelf {
    merge(left: set<int64>, right: set<int64>): set<int64>;
    index(books: list<Book>): map<string, Book>;
}
```

🟨 **TypeScript · Merge Two Sets and Index Books by Title**

```ts
const merged: ReadonlySet<bigint> = bookshelf.merge(new Set([1n]), new Set([1n, 2n]));
const byTitle: ReadonlyMap<string, Book> = bookshelf.index([first]);
```

Every call returns a new `Set` or `Map`. A key that comes back twice from the other language fails with `PolyGlueStatus.InvalidDescriptor`, because there is no last-wins rule.

### 🧾 Results

A `Result<T, E>` return value is a frozen object tagged by `ok`. TypeScript sees a discriminated union, so you reach `value` or `error` after checking `ok`. A `Result<void, E>` success has no `value`.

📄 **IDL · Describe a Sign-In That Can Be Denied**

```idl
enum Denial { Locked = 1, Expired = 2 }
interface Account { login(user: string): Result<int32, Denial>; }
```

🟨 **TypeScript · Sign In and Check the Answer**

```ts
const login = account.login("ana");

if (login.ok) {
    console.log(login.value);
} else {
    console.log(login.error === Denial.Locked);
}
```

A business error is an ordinary failure result, never an exception. A JavaScript implementation returns `{ ok: true, value }` or `{ ok: false, error }`. Returning anything without a boolean `ok` is a runtime failure, so the caller gets `PolyGlueError`, not a business error.

A result can also be a parameter, a record field, a list element or an optional payload. A record keeps a frozen copy of each result, and its constructor checks the active branch, so a result without a boolean `ok` throws a `TypeError`. `bytes` and lists inside a stored result read as a new copy every time, so changing one never changes the record.

📄 **IDL · Describe a Referee That Reviews Scores**

```idl
record Verdict {
    points: Result<int32, Denial>;
    note: Result<string, Failure>;
}

interface Referee {
    review(verdict: Verdict): Verdict;
    pick(score: optional<Result<int32, Denial>>): optional<Result<int32, Denial>>;
    tally(scores: list<Result<int32, Denial>>, done: Result<void, Failure>): list<Result<int32, Denial>>;
}
```

🟨 **TypeScript · Review a Verdict and Tally Scores**

```ts
const reviewed = referee.review(new Verdict({ ok: true, value: 41 }, { ok: false, error: new Failure(3, "late") }));
const points = reviewed.points.ok ? reviewed.points.value : 0;
const scores = referee.tally([{ ok: true, value: 1 }, { ok: false, error: Denial.Locked }], { ok: true });
```

These snippets come from [examples/wasm/checks](../../examples/wasm/checks), where C++ and JavaScript each implement the referee and check the other in Node and Chromium.

### 🔀 Variants

A variant value is a frozen object tagged by its case name, with the payload in `value`. A case without a payload has no `value`. TypeScript sees a discriminated union, so you reach the payload after checking `tag`. Build a value with the generated constructors, which check the payload, or pass any object with a known `tag` and a valid `value`. `bytes` and lists in `value` read as a new copy every time, so changing one never changes the variant.

📄 **IDL · Describe a Shape With Several Kinds**

```idl
variant Shape { Circle: float64; Label: string; Badge: Failure; Point; }
```

🟨 **TypeScript · Grow a Circle and Check Its Kind**

```ts
const grown = planner.grow(Shape.Circle(1.5));

if (grown.tag === "Circle") {
    console.log(grown.value);
}
```

Compare two variant values by content with `Shape.equals(left, right)`, and hash one with `Shape.hashCode(value)`, with the same rules as records.

An unknown tag or a wrong payload throws a `TypeError`. A tag from C++ that the IDL does not declare fails with `PolyGlueStatus.InvalidDescriptor`. A case can hold an interface reference, an optional or a list of them, or a record that holds them, in both directions.

### 📅 Dates, Timestamps and Durations

A `date` is a `PolyGlueDate`: a calendar date between 0001-01-01 and 9999-12-31 with no time and no time zone, so it never moves to another day. Create one with `new PolyGlueDate(year, month, day)` or `PolyGlueDate.fromEpochDays(days)`. An invalid day, such as February 29 in 1900, throws a `RangeError`.

A `timestamp` is a `bigint` of UTC microseconds since 1970, and a `duration` is a `bigint` of nanoseconds. Both are exact over the whole 64-bit range, including negative instants. `PolyGlueTimestamp.fromDate(date)` and `PolyGlueTimestamp.toDate(microseconds)` convert to and from a JavaScript `Date`. A `Date` holds whole milliseconds, so `toDate` throws a `RangeError` instead of rounding a finer value.

🟨 **TypeScript · Plan the Next Event From a Date**

```ts
import { Event, PolyGlueDate, PolyGlueTimestamp, Shape } from "./generated/checks.mjs";

const event = new Event("launch", new PolyGlueDate(2000, 2, 29), PolyGlueTimestamp.fromDate(new Date(0)), 5n, Shape.Point());
const next = planner.next(event);
console.log(next.day.toString(), PolyGlueTimestamp.toDate(next.at));
```

### 📌 Constants

A public constant becomes a frozen export named in SCREAMING_SNAKE_CASE. A 64-bit constant is a `bigint` with its exact value, a float keeps its exact value and sign, including `-0`, a list or array constant is a frozen array, a `bytes` constant is a frozen array of numbers, and an `optional` constant is `null` when the IDL sets it to `null`.

📄 **IDL · Describe a Largest Number and a List of Names**

```idl
const LARGEST: uint64 = 18446744073709551615;
const NAMES: list<string> = ["a", "b"];
```

🟨 **TypeScript · Read the Largest Number and the First Name**

```ts
import { LARGEST, NAMES } from "./generated/checks.mjs";

const largest: bigint = LARGEST;
const first: string | undefined = NAMES[0];
```

These snippets come from [examples/wasm/checks](../../examples/wasm/checks), which the WASM workflow builds and runs in Node and Chromium.

### 🔌 Interfaces

An interface becomes a JavaScript class with the same name, and in TypeScript the interface and the class share that name. `services` uses the class to find the slot. Every reference a PolyGlue call returns is an instance of the class, and of the class of each base interface, so `instanceof` checks a reference. You never construct the class itself: `new Store()` throws `TypeError`.

📄 **IDL · Describe a Store You Can Reset**

```idl
interface Store {
    reset(): void;
}
```

🟨 **TypeScript · Implement the Store With a Plain Object**

```ts
const provider: Store = { reset() {} };
ServiceRegistry.set(Store, provider);
const store = ServiceRegistry.get(Store);
store.reset();
```

A class that implements the interface may also extend its class, so its objects are instances of it too.

🟨 **TypeScript · Implement the Store With a Class**

```ts
class MemoryStore extends Store {
    reset(): void {}
}

ServiceRegistry.set(Store, new MemoryStore());
const store = ServiceRegistry.get(Store);
const isStore: boolean = store instanceof Store;
```

Provider methods must return synchronously. If a JavaScript provider throws or returns a `Promise`, the caller gets the status `PolyGlueStatus.ProviderFailed`. A method declared `void` may return any other value, such as an arrow function that returns `push`, and PolyGlue ignores it.

`PolyGlue.close()` detaches JavaScript from the app binary. It clears the services JavaScript set, ends its observations and every reference JavaScript still holds, which then fails with `PolyGlueStatus.ClosedAttachment`. It throws `PolyGlueStatus.DrainPending` while native code still holds a JavaScript object, and you call it again later. The next use attaches JavaScript again without another load. Most apps never call it, because the page ends. [Detach a Language](../threading.md#-detach-a-language) explains when to use it.

🟨 **JavaScript / TypeScript · Detach JavaScript**

```js
PolyGlue.close();
```

### 🔌 Static Factories and Interface Values

Mark an interface with the languages that implement it. A `+cpp` interface with a `static` factory is implemented in C++, and JavaScript calls it directly through the export of the same name. A listener marked `+js` can be implemented in JavaScript and passed to C++ as an argument.

📄 **IDL · Describe a Greeter With a Listener**

```idl
interface Greeter +cpp {
    static create(prefix: string): Greeter;
    greet(name: string): Greeting;
    announce(listener: GreetingListener, name: string): int32;
}

interface GreetingListener +cpp +js {
    onGreeting(greeting: Greeting): void;
}
```

🟨 **JavaScript · Greet Someone and Announce It to a Listener**

```js
import { Greeter } from "./generated/wasm/greetings.mjs";

const greeter = Greeter.create("Hello");
const count = greeter.announce({ onGreeting: (greeting) => console.log(greeting.text) }, "Ana");
```

- A returned interface is a proxy. The garbage collector releases its C++ object when you stop using it. Call `release()` to free it at once, and a call on a released proxy throws `PolyGlueStatus.StaleHandle`.
- A JavaScript object passed as an interface argument is bound for the call. C++ can keep its own reference and call it later.
- JavaScript can only pass an object that implements an interface marked `+js`, or a proxy that a PolyGlue call returned. Anything else throws `TypeError`.
- A JavaScript implementation can take and return interfaces. It receives a C++ object as a proxy that it may keep. Returning a proxy hands its reference to the caller, so do not use or release it afterwards.
- A call-only interface such as `Greeter` declares `release()` in TypeScript, because every value of it comes from a PolyGlue call.
- An operation of an interface that JavaScript may implement returns references with an optional `release` in TypeScript, because your implementation returns its own object there. Call it as `item.release?.()`.
- An interface can also sit inside a record or an optional. The implementations in a record you pass stay bound until the call returns, and a record a call returns holds proxies that the garbage collector releases like any other.
- An interface with only static operations is a class of static functions, with no instances and no service slot.
- The class, such as `Greeter`, also names the service slot. `ServiceRegistry.set` accepts only an interface JavaScript may implement, so TypeScript rejects `ServiceRegistry.set(Greeter, ...)` for a `+cpp` interface, and a class implemented in another language cannot be extended or constructed.

The full example is [greetings/interop-check.mjs](../../examples/wasm/greetings/interop-check.mjs).

### ⏳ Async Operations

An `async` operation returns a `Promise`. A C++ implementation can finish it right away or later, and the browser and Node never block while it is pending.

📄 **IDL · Describe a Post Office With Async Work**

```idl
record Parcel {
    name: string;
    size: int32;
}

interface PostOffice +cpp {
    async twice(value: int64): int64;
    async refuse(): void;
}

interface Courier +js +cpp {
    async deliver(parcel: Parcel): string;
}
```

🟨 **TypeScript · Double a Number and Deliver a Parcel**

```ts
const doubled: bigint = await postOffice.twice(21n);

ServiceRegistry.set(Courier, {
    async deliver(parcel) {
        return `${parcel.name} x${parcel.size}`;
    },
});
```

- A failed C++ operation rejects with a `PolyGlueError` that has its status. An invalid argument rejects before the operation starts.
- A JavaScript implementation returns a promise. When it rejects with a `PolyGlueError`, C++ receives that status. When it rejects with an error named `AbortError`, C++ receives `PolyGlueStatus.Cancelled`. Any other error, or a value of the wrong type, becomes `PolyGlueStatus.ProviderFailed`, and a value that the adapter of an external type rejects becomes `PolyGlueStatus.ConversionFailed`. The caller also receives the message of the error.
- When C++ cancelled the call before it reached JavaScript, the implementation is not called.
- Interfaces passed to an async operation stay bound until its promise settles.

A `static async` operation of a C++ interface is a static method that returns a `Promise`, so you call it without an instance.

📄 **IDL · Describe a Timer That Rings Later**

```idl
interface Timer +cpp {
    static async alarm(label: string, minutes: int32): string;
}
```

🟨 **TypeScript · Set an Alarm and Wait for It**

```ts
const alarm: string = await Timer.alarm("tea", 4);
```

A static operation can return an interface with async operations that JavaScript only calls. `create()` returns a new C++ object, and `shared()` returns the one object the C++ code keeps.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🟨 **TypeScript · Fetch a Page With the Shared Client**

```ts
const response = await HttpClient.shared().fetch("https://example.com");
```

The post office checks in [tasks/interop-check.mjs](../../examples/wasm/tasks/interop-check.mjs) cover `create()` and `shared()`.

The full example is [tasks/interop-check.mjs](../../examples/wasm/tasks/interop-check.mjs).

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them. [interop-check.mjs](../../examples/wasm/tasks/interop-check.mjs) checks both directions.

📄 **IDL · Describe a Post Office and a Lab That Pass Customers**

```idl
record Visit {
    customer: Customer;
    note: string;
}

interface PostOffice +cpp {
    async greet(visits: list<Visit>): optional<Visit>;
}

interface Lab +js {
    async welcome(visit: Visit): list<Customer>;
}
```

🟨 **TypeScript · Greet Two Visits**

```ts
const customer: Customer = { watch: () => 1, hold: () => {} };
const last = await postOffice.greet([new Visit(customer, "a"), new Visit(customer, "b")]);
```

🟨 **TypeScript · Welcome a Visit With a Promise**

```ts
const lab: Lab = {
    welcome: async (visit) => [visit.customer],
};
```

### 📞 Callbacks

A callback is a JavaScript function. Pass a function where an operation takes a callback, and receive a function where C++ passes one to your implementation.

📄 **IDL · Describe a Post Office That Reports Progress**

```idl
callback Progress(done: int32, total: int32): bool;

interface PostOffice +cpp {
    count(steps: int32, progress: Progress): int32;
    keep(@ownership("retained") progress: Progress): void;
}

interface Customer +js +cpp {
    watch(progress: Progress): int32;
}
```

🟨 **TypeScript · Count Steps While Checking the Progress**

```ts
const accepted = postOffice.count(5, (done, total) => done < 3);
postOffice.keep((done) => done % 2 === 0);
```

The ownership of the parameter decides how long a function from C++ works in your implementation:

- A plain callback works only during the call. Calling it later fails with `PolyGlueStatus.StaleHandle`.
- `@ownership("retained")` keeps it until the garbage collector frees the function, or until you call its `release()` to free it at once.
- `@ownership("one-shot")` works only during the call, for one call. A second call fails with `PolyGlueStatus.InvalidState`.

#### 🔖 Interfaces in Callbacks

A callback takes and returns interface references. A function may keep a reference it receives after the call. This code comes from [examples/wasm/tasks](../../examples/wasm/tasks).

📄 **IDL · Describe Callbacks That Pass Stamps**

```idl
callback Inspect(stamp: Stamp): string;

callback Carve(text: string): Stamp;

interface PostOffice +cpp {
    inspect(inspect: Inspect): string;
    carve(carve: Carve): string;
}
```

🟨 **JavaScript · Inspect and Carve Stamps**

```javascript
const mark = postOffice.inspect((stamp) => stamp.mark());
const carved = postOffice.carve((text) => ({ mark: () => `${text}?` }));
```

🟨 **JavaScript · Read the Stamp a C++ Lambda Returns**

```javascript
const tracer = {
  trace: async () => 0,
  stamp: (carve) => carve("late").mark(),
};
```

#### ↩️ Returned Callbacks

An operation can return a callback. The caller owns the function, so it may keep it and call it later. Its optional `release()` frees the native reference at once. This code comes from [examples/wasm/tasks](../../examples/wasm/tasks).

📄 **IDL · Describe a Tracer That Returns a Label**

```idl
callback Label(value: string): string;

interface Tracer +js {
    tagger(prefix: string): Label;
}
```

🟨 **JavaScript · Return a Label Function**

```javascript
const tracer = {
  trace: async () => 0,
  stamp: () => "",
  tagger: (prefix) => (text) => prefix + text,
};
```

🟨 **JavaScript · Call the Returned Pacer Later**

```javascript
const pace = postOffice.pacer(2);
const goesOn = pace(1, 3);
```

#### ❔ Optional Callbacks

A synchronous operation can take an optional callback. Pass `null` for no callback. A present callback has the lifetime of its parameter. This code comes from [examples/wasm/tasks](../../examples/wasm/tasks).

📄 **IDL · Describe a Tracer That Takes an Optional Label**

```idl
interface Tracer +js {
    relabel(text: string, label: optional<Label>): string;
}
```

🟨 **JavaScript · Name the Text With an Optional Function**

```javascript
const tracer = {
  relabel: (text, label) => (label === null ? text : label(text)),
};
```

🟨 **JavaScript · Pass No Function, Then One**

```javascript
const quiet = postOffice.maybe(3, null);
const counted = postOffice.maybe(3, (done) => done !== 2);
```

#### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Progress(done: int32, total: int32): bool;
callback Label(value: string): string;
callback Survey(count: int32, progress: Progress): int32;
callback Brand(prefix: string): Label;

interface Tracer +js {
    survey(count: int32, survey: Survey): int32;
    brand(brand: Brand): string;
}
```

🟨 **JavaScript · Hand the Survey a Progress Function**

```javascript
const tracer = {
  survey: (count, survey) => survey(count, (done) => done % 2 === 1),
  brand: (brand) => brand("<")("x"),
};
```

🟨 **JavaScript · Pass a Survey and a Brand**

```javascript
const accepted = postOffice.survey(4, (count, progress) => Array.from({ length: count }, (_, index) => index + 1).filter((done) => progress(done, count)).length);
const branded = postOffice.brand((prefix) => (text) => prefix + text);
```

#### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe an Envelope That Holds Label Callbacks**

```idl
callback Label(value: string): string;

record Envelope {
    name: string;
    label: Label;
    spare: optional<Label>;
}

interface Sealer +js {
    envelope(prefix: string): Envelope;
    seal(envelope: Envelope): string;
    reseal(text: string): string;
    labels(prefixes: list<string>): list<Label>;
    attempt(prefix: string): Result<Label, Refusal>;
}
```

🟨 **JavaScript · Return and Keep Label Functions Inside Values**

```js
/** @type {Envelope | null} */
let sealed = null;

const sealer = {
    envelope: (prefix) => new Envelope("js", (text) => prefix + text, { spare: (text) => `${text}?` }),
    seal: (kept) => {
        sealed = kept;
        return kept.label("w");
    },
    reseal: (text) => (sealed === null ? "" : sealed.label(text)),
    labels: (prefixes) => prefixes.map((prefix) => (text) => prefix + text),
    attempt: (prefix) => (prefix.length > 0 ? { ok: true, value: (text) => prefix + text } : { ok: false, error: Refusal.Closed }),
};
```

🟨 **JavaScript · Pass an Envelope and Call the Callbacks a Value Holds**

```js
postOffice.seal(new Envelope("js", (text) => `${text}!`));
const envelope = postOffice.envelope("#");
const named = envelope.label("x");
const labels = postOffice.labels(["a", "b"]);
const attempted = postOffice.attempt("t");
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Mark and a Board of Labels**

```idl
variant Mark {
    Plain: string;
    Named: Label;
}

interface Sealer +js {
    markOf(prefix: string): Mark;
    boards(prefixes: list<string>): map<string, Label>;
}
```

🟨 **TypeScript · Return Labels in a Variant and a Map**

```ts
const sealer = {
    markOf: (prefix: string) => Mark.Named((text) => prefix + text),
    boards: (prefixes: readonly string[]) => new Map(prefixes.map((prefix) => [prefix, (text: string) => prefix + text])),
};
```

🟨 **TypeScript · Call the Labels a Variant and a Map Hold**

```ts
const markOf = postOffice.markOf("#");
const named = markOf.tag === "Named" ? markOf.value("x") : "";
const boards = postOffice.boards(["m", "n"]);
const boarded = boards.get("m")?.("x");
```

#### 🔁 Callbacks in Async Operations

An async operation takes callbacks too. The operation keeps a plain callback until its promise settles, so C++ may call your function after the call that started the operation returned, and your async implementation may call a C++ callback between awaits. A call after the operation settles fails with `PolyGlueStatus.StaleHandle`. An async operation also takes optional callbacks and completes with a callback that the caller owns. A one-shot callback works once until a C++ operation completes, and a JavaScript implementation of an async operation takes no one-shot callback, because the lease ends when its dispatch returns. This code comes from [examples/wasm/tasks](../../examples/wasm/tasks).

📄 **IDL · Describe a Tally That Reports Progress Later**

```idl
interface PostOffice +cpp {
    async tally(steps: int32, progress: Progress): int32;
}

interface Tracer +js {
    async trace(steps: int32, progress: Progress): int32;
}
```

🟨 **TypeScript · Tally While Checking the Progress**

```ts
const tallied = await postOffice.tally(4, (done) => done < 3);
```

🟨 **TypeScript · Report Each Step Between Awaits**

```ts
const tracer = {
    async trace(steps: number, progress: Progress): Promise<number> {
        let done = 0;

        while (done < steps && progress(done + 1, steps)) {
            await new Promise((resolve) => setTimeout(resolve, 0));
            done++;
        }

        return done;
    },
};
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface PostOffice +cpp {
    async pacing(step: int32): Progress;
}
```

🟨 **TypeScript · Keep the Progress Function**

```ts
const pacing = await postOffice.pacing(2);
const paced = pacing(1, 3) && !pacing(2, 3);
```

🟨 **TypeScript · Complete With a Progress Function**

```ts
const waiter = {
    async pacing(step: number) {
        await new Promise((resolve) => setTimeout(resolve, 10));
        return (done: number, total: number) => done + step <= total;
    },
};
```

### 🧬 Inheritance

A derived interface extends its base in TypeScript, and a proxy of a derived interface also has every inherited operation. A reference of a base interface casts down with the derived interface's `cast`, which returns `null` when the implementation does not advertise that interface. The result is a view of the same reference, so releasing either releases both, and the garbage collector releases it once neither is used. A JavaScript object casts when it implements every operation, and a JavaScript object passed or stored as a base binds as the most derived interface it has every operation of, so C++ casts it down too.

🟨 **JavaScript · Adopt a Resident and Treat It as a Dog**

```js
const resident = keeper.adopt();
const dog = Dog.cast(resident);
dog?.bark(2);

const pup = { name: () => "Bo", legs: () => 3, bark: () => "yip" };
keeper.describe(pup);
```

### 🧪 Generic Records

JavaScript has no generic records, so each concrete instance becomes a class named after it, such as `PageTag` for `Page<Tag>` and `PageInt64` for `Page<int64>`. A `specialize` alias, such as `specialize Page<Tag> as TagPage;`, exports the same class under its own name.

🟨 **JavaScript · Get a Page of Tags**

```js
const page = keeper.tags(3);
page instanceof TagPage && page instanceof PageTag; // true
```

### 🛑 Cancellation

A `CancellationToken` parameter takes an `AbortSignal`. Aborting it requests cancellation and grants no other authority. A call with a signal that is already aborted fails with `PolyGlueStatus.Cancelled` before the implementation runs, whether the operation is synchronous or async. Aborting while the promise is pending cancels the operation. A JavaScript implementation receives an `AbortSignal` that aborts when its caller cancels, and it is observed until the call or its promise settles.

🟨 **JavaScript · Cancel a Wait With an Abort Controller**

```js
const controller = new AbortController();
const pending = timer.wait(0, controller.signal);
controller.abort(); // pending rejects with PolyGlueStatus.Cancelled
```

A promise has no cancel method. So every async method of an interface you only call, and every static async operation, also has a `start` method when it declares no `CancellationToken`. It starts the same operation and returns a `PolyGlueAsyncCall` with the `promise` and a `cancel()` function. Cancelling asks the operation to stop, and the promise still settles once: it rejects with `PolyGlueStatus.Cancelled` when the cancellation wins. Calling `cancel()` after the promise settled does nothing. An interface you implement in JavaScript has no `start` methods, because your own object needs none.

📄 **IDL · Describe a Timer Without a Token**

```idl
interface Timer +cpp {
    static shared(): Timer;
    async linger(size: int32): int32;
}
```

🟨 **JavaScript · Cancel a Linger Through Its Start Method**

```js
const call = Timer.shared().startLinger(0);
call.cancel(); // call.promise rejects with PolyGlueStatus.Cancelled
```

🟨 **TypeScript · Keep the Call Typed**

```ts
const call: PolyGlueAsyncCall<number> = Timer.shared().startLinger(5);
const size: number = await call.promise;
```

### 🌊 Streams

A `Stream<T>` result is an `AsyncIterable<T>`. Iterating it subscribes once, keeps a window of demand and delivers items in order. Leaving the loop early cancels the subscription and ends a `next()` that still waits for an item, a failed stream throws a `PolyGlueError` with its status and the producer's message in `details`, and a second iteration throws `PolyGlueStatus.InvalidState`. A stream that is never iterated releases its source when it is garbage collected. A JavaScript implementation returns any `AsyncIterable`, such as an async generator, and PolyGlue asks it for items only after a subscriber asks for them. When the reader leaves, PolyGlue calls `return()` on the iterator at once, even while its `next()` still waits. An async generator runs its `finally` blocks once that `next()` settles. An item that cannot be encoded ends the stream as `ProviderFailed`, or as `ConversionFailed` when the adapter of an external type rejects it.

🟨 **JavaScript · Read Each Number From a Stream**

```js
for await (const value of keeper.count(40n)) {
    console.log(value);
}
```

An item can also hold interfaces and `PolyGlueData` buffers inside a record, an optional, a list, a map, a `Result` or a variant, in both directions. Each item holds its own references.

📄 **IDL · Stream Proofs Through C++**

```idl
interface Feed +js {
    proofs(): Stream<Proof>;
}

interface Keeper +cpp {
    relayProofs(feed: Feed): Stream<Proof>;
}
```

🟨 **JavaScript · Stream Proofs and Read Them Back**

```js
const feed = {
    async *proofs() {
        yield new Proof(PolyGlueData.copyOf(new Uint8Array([1, 2])), "proof 0");
    },
};

for await (const proof of keeper.relayProofs(feed)) {
    console.log(proof.caption, proof.photo.toBytes());
}
```

### 🧱 Buffers

`DataView`, `MutableDataView` and `DataRef` parameters take a `PolyGlueData`. It holds one reference to shared bytes in the app binary's memory, so a call lends them to C++ without copying. A `DataRef` result is a new `PolyGlueData` that shares the same bytes.

📄 **IDL · Describe a Darkroom**

```idl
interface Darkroom +cpp {
    static create(): Darkroom;
    checksum(photo: DataView): uint32;
    invert(photo: MutableDataView): void;
    keep(photo: DataRef): void;
    kept(): DataRef;
}
```

🟨 **JavaScript · Edit a Photo in Place**

```js
const darkroom = Darkroom.create();
const photo = PolyGlueData.copyOf(new Uint8Array([1, 2, 3, 250]));

console.log(darkroom.checksum(photo));
darkroom.invert(photo);
darkroom.keep(photo.slice(1, 2));
console.log(darkroom.kept().toBytes());
```

- `PolyGlueData.copyOf(bytes)` copies a `Uint8Array` once, and `PolyGlueData.allocate(size)` makes zero-filled storage.
- `size`, `slice(offset, length)` and `toBytes()` read the buffer. A slice shares the same bytes, and `toBytes()` is an explicit copy.
- A view only exists during its call. C++ that keeps a `DataRef` holds its own reference, so the bytes stay alive after you release yours.
- The garbage collector releases a `PolyGlueData` you no longer use. Call `release()` to free a large buffer at once. A second `release()` does nothing, and a later use throws `PolyGlueStatus.StaleHandle`.
- A stream of `DataRef` items gives each item as its own `PolyGlueData`, and a JavaScript stream can yield them too.
- `write(bytes, offset)` copies a `Uint8Array` into the storage. Bytes past the end throw `PolyGlueStatus.InvalidArgument`.

A JavaScript implementation receives buffers too. A `DataView` or `MutableDataView` is a `PolyGlueData` that lives only for the call: read or write it there, because any use after the call returns throws `PolyGlueStatus.StaleHandle`. A `DataRef` it receives is its own reference, so it can keep it. A `DataRef` it returns goes to C++ without a copy. A `DataRef` inside a record, an optional, a list, a map value or a `Result` follows the same rules in both directions.

📄 **IDL · Describe a Retoucher Written in JavaScript**

```idl
interface Retoucher +js {
    measure(photo: DataView): uint32;
    brighten(photo: MutableDataView): void;
    pin(photo: DataRef): void;
    print(size: int32): DataRef;
}
```

🟨 **JavaScript · Retouch the Photo C++ Lends**

```js
let pinned = null;
const retoucher = {
    measure: (photo) => photo.toBytes().reduce((sum, byte) => sum + byte, 0),
    brighten: (photo) => photo.write(photo.toBytes().map((byte) => byte + 10)),
    pin: (photo) => {
        pinned = photo;
    },
    print: (size) => {
        const printed = PolyGlueData.allocate(size);
        printed.write(new Uint8Array(size).map((_, index) => 7 + index));
        return printed;
    },
};
console.log(Darkroom.retouch(retoucher));
```

A JavaScript function passed as a callback receives buffers the same way.

🟨 **JavaScript · Tint a Photo in a Function**

```js
const tinted = Darkroom.tint((photo, shade) => {
    const offset = shade.toBytes()[0];
    photo.write(photo.toBytes().map((byte) => byte + offset));
    return PolyGlueData.copyOf(new Uint8Array([4, 2]));
});
```

This comes from [interop-check.mjs](../../examples/wasm/advanced/interop-check.mjs).

An async operation takes and returns a `DataRef` too, in both directions. The operation keeps its own reference until it completes, so an `async` implementation can read it after an `await`.

📄 **IDL · Develop a Photo Asynchronously**

```idl
interface Lab +js {
    async develop(photo: DataRef): DataRef;
}
```

🟨 **JavaScript · Develop the Photo C++ Passes**

```js
const lab = {
    async develop(photo) {
        return PolyGlueData.copyOf(photo.toBytes().map((byte) => byte + 1));
    },
};
```

🟨 **JavaScript · Develop a Photo in C++**

```js
const developed = await postOffice.develop(PolyGlueData.copyOf(new Uint8Array([1, 2, 3])));
```

A `DataRef` also crosses inside the records, lists and optionals of an async operation, in both directions. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Proofs Asynchronously**

```idl
record Proof {
    photo: DataRef;
    caption: string;
}

interface Lab +js {
    async mount(proofs: list<Proof>): optional<Proof>;
}

interface PostOffice +cpp {
    async album(proof: Proof): list<Proof>;
}
```

🟨 **JavaScript · Mount the Proofs C++ Passes**

```js
const lab = {
    async mount(proofs) {
        const last = proofs[proofs.length - 1];
        return last === undefined ? null : new Proof(last.photo, `${last.caption} mounted`);
    },
};
```

🟨 **JavaScript · Build an Album in C++**

```js
const proofs = await postOffice.album(new Proof(PolyGlueData.copyOf(new Uint8Array([4, 5, 6])), "noon"));
```

This comes from [the tasks check](../../examples/wasm/tasks/interop-check.mjs).

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes a `PolyGlueWeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or `null` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value and a `Result` value of a synchronous operation, in both directions. This code comes from [examples/wasm/advanced](../../examples/wasm/advanced).

📄 **IDL · Remember a Darkroom Weakly**

```idl
record Sighting {
    name: string;
    target: WeakRef<Darkroom>;
    backup: optional<WeakRef<Darkroom>>;
}

interface Retoucher +js {
    notice(darkroom: WeakRef<Darkroom>): WeakRef<Darkroom>;
    redirect(darkroom: WeakRef<Darkroom>, sighting: Sighting): Sighting;
}

interface Darkroom +cpp {
    static create(): Darkroom;
    remember(darkroom: WeakRef<Darkroom>): void;
    recall(): WeakRef<Darkroom>;
    resight(sighting: Sighting): Sighting;
}
```

🟦 **C++ · Keep a Weak Darkroom**

```cpp
void remember(polyglue::WeakRef<Darkroom> darkroom) override {
    storedRemembered = std::move(darkroom);
}

polyglue::WeakRef<Darkroom> recall() override {
    return storedRemembered;
}
```

🟨 **JavaScript · Hand C++ a Weak Darkroom**

```javascript
const room = Darkroom.create();
const keeper = Darkroom.create();
const weak = Darkroom.weaken(room);
keeper.remember(weak);
const sighted = keeper.resight(new Sighting("door", weak, { backup: weak }));
const locked = sighted.target.lock();
```

🟨 **JavaScript · Receive and Return Weak Darkrooms in an Implementation**

```javascript
const retoucher = {
    notice: (darkroom) => darkroom,
    redirect: (darkroom, sighting) => new Sighting(`${sighting.name} redirected`, darkroom, { backup: sighting.target }),
};
```

🟨 **TypeScript · Type a Weak Darkroom**

```typescript
const weak: PolyGlueWeakRef<Darkroom> = Darkroom.weaken(Darkroom.create());
const locked: Darkroom | null = new Sighting("door", weak).target.lock();
```

Each interface with instances gets a `weaken()` function, which weakens a reference that another language implements, such as the darkroom C++ created. A JavaScript object has no native owner, so weakening one throws a `PolyGlueError` with `InvalidArgument`. The object `lock()` returns is a strong reference, so the implementation stays alive until you call its `release()` or the garbage collector frees it. The weak reference has its own `release()`, which frees the weak ticket at once and never affects the implementation.

Arrays, maps and results hold weak references too, and each one stays weak.

📄 **IDL · Line Up Darkrooms Weakly**

```idl
interface Retoucher +js {
    line(darkrooms: list<WeakRef<Darkroom>>): list<WeakRef<Darkroom>>;
    first(darkrooms: list<WeakRef<Darkroom>>): Result<WeakRef<Darkroom>, string>;
}

interface Darkroom +cpp {
    occupant(named: map<string, WeakRef<Darkroom>>, name: string): Result<WeakRef<Darkroom>, string>;
}
```

🟨 **JavaScript · Find the Darkroom of a Name**

```javascript
const occupant = keeper.occupant(new Map([["attic", weak]]), "attic");

if (occupant.ok) {
    const locked = occupant.value.lock();
}
```

🟨 **JavaScript · Receive and Return Arrays and Results of Weak Darkrooms**

```javascript
const retoucher = {
    line: (darkrooms) => [...darkrooms].reverse(),
    first: (darkrooms) => (darkrooms.length > 0 ? { ok: true, value: darkrooms[0] } : { ok: false, error: "nobody" }),
};
```

A record field holds lists, maps and results of weak references the same way.

📄 **IDL · Group Darkrooms Weakly in a Record**

```idl
record Crowd {
    members: list<WeakRef<Darkroom>>;
    rooms: map<string, WeakRef<Darkroom>>;
    lead: Result<WeakRef<Darkroom>, string>;
}
```

🟨 **JavaScript · Regroup a Crowd**

```javascript
const backup = Darkroom.weaken(keeper);
const crowd = new Crowd([weak, backup], new Map([["attic", weak]]), { ok: true, value: backup });
const regrouped = keeper.regroup(crowd);
const first = regrouped.members[0].lock();
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Darkrooms**

```idl
interface Timer +cpp {
    async noticeLater(darkroom: WeakRef<Darkroom>): WeakRef<Darkroom>;
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}

interface Retoucher +js {
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}
```

🟨 **JavaScript · Regroup a Crowd Later**

```javascript
const retoucher = {
    regroupLater: async (lead, crowd) => new Crowd([...crowd.members].reverse(), crowd.rooms, { ok: true, value: lead }),
};
```

🟨 **JavaScript · Await Weak Darkrooms**

```javascript
const timer = Timer.shared();
const noticed = await timer.noticeLater(weak);
const regrouped = await timer.regroupLater(weak, crowd);
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Darkrooms**

```idl
interface Timer +cpp {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}

interface Retoucher +js {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}
```

🟨 **JavaScript · Stream the Members**

```javascript
const retoucher = {
    async *members(crowd) {
        yield* crowd.members;
    },
};
```

🟨 **JavaScript · Read Weak Darkrooms**

```javascript
const members = [];

for await (const member of timer.members(crowd)) {
    members.push(member);
}
```

### 📥 Modules

A module can use the types of another module. Both modules share one WebAssembly instance: build their two `<module>-wasm.cpp` files, here `domain-wasm.cpp` and `accounts-wasm.cpp`, into one Emscripten module, with the support folder of one bundle.

📄 **YAML · Point a Module at Another Module**

```yaml
# domain/module.yaml
targets:
  wasm: {include_prefix: app/domain}
  javascript: {module: "@accounts/domain"}
  typescript: {}
```

The importing module writes the package name in its `import` statement, and its own package lists that package under `peerDependencies`, so install both in your app. Without a `javascript` or `typescript` block, set `targets.wasm.module` to the specifier: a package name, or a path relative to the importing bundle, such as `../domain/domain.mjs`. Both modules compile into one app binary, named once in the project YAML, and one `PolyGlue.load` serves every module. The importing module also checks the native glue of every module it imports on its first call.

🟨 **TypeScript · Use Accounts and the Domain Together**

```ts
import { Account, Accounts, PolyGlue } from "@accounts/accounts";
import { Clock, Role, ServiceRegistry, User } from "@accounts/domain";

await PolyGlue.load();
const role = Accounts.create().save(new Account(new User(1n, "ann"), Role.Member));
ServiceRegistry.set(Clock, { now: () => 1n });
```

`PolyGlueError`, `PolyGlueDate`, `PolyGlueData` and `PolyGlueWeakRef` are the same classes in every module, so you may import them from any one, and `instanceof PolyGlueError` also finds an error of another module.

The full example is [verify-modules.mjs](../../examples/wasm/modules/app/verify-modules.mjs), which runs in Node.js and Chromium.

#### 🧬 Inherit an Interface of Another Module

📄 **IDL · Describe an Audit Clock That Inherits the Domain Clock**

```idl
import domain.{Clock};

interface AuditClock : Clock +cpp +js {
    drift(): int64;
}
```

🟨 **JavaScript · Store a JavaScript Audit Clock as the Domain Clock**

```js
const auditClock = { now: () => 40n, drift: () => 3n };
ServiceRegistry.set(Clock, auditClock);
const drift = AuditClock.cast(ServiceRegistry.get(Clock))?.drift();
```

The accounts module declares `AuditClock` under the domain `Clock` when the app imports it. So a JavaScript object with `now` and `drift` binds as an audit clock even when the domain module passes or stores it, and C++ and `AuditClock.cast` find its drift. A proxy that the accounts module returns also casts through the domain module, because every module shares one map from proxies to their native references.

#### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous.

📄 **IDL · Describe a Storm Lantern That Is Also a Lantern**

```idl
interface Lantern +cpp +js {
    async light(minutes: int32): int32;
}

interface StormLantern : Lantern +cpp +js {
    async flash(): string;
    fuel(): int32;
}
```

🟨 **JavaScript · Store a Storm Lantern as the Lantern and Cast It Back**

```js
const stormLantern = { light: async (minutes) => minutes * 3, flash: async () => "lit", fuel: () => 2 };
ServiceRegistry.set(Lantern, stormLantern);
const lantern = ServiceRegistry.get(Lantern);
const minutes = await lantern.light(4);
const flash = await StormLantern.cast(lantern)?.flash();
```

A JavaScript object with every operation of `StormLantern` binds as a storm lantern, so C++ casts it down when it arrives as a lantern. [interop-check.mjs](../../examples/wasm/advanced/interop-check.mjs) also checks a C++ storm lantern and an `Aviary` that inherits the synchronous `Resident`, in Node.js and Chromium.

### ✏️ Names

`@c.name` renames the C symbols of a declaration. JavaScript names do not change.

📄 **IDL · Describe a Store With a Custom C Name**

```idl
@c.name("acme_store")
interface Store {
    reset(): void;
}
```

🟨 **TypeScript · Set and Get the Store**

```ts
ServiceRegistry.set(Store, { reset() {} });
const store = ServiceRegistry.get(Store);
```

The C functions now use `acme_store` instead of `store`, for example `demo_acme_store_bind` in the module `demo`. `@cpp.name` renames only the C++ class, and the JavaScript names still come from the IDL names.

JavaScript has no overloading, so every overload needs its own JavaScript name with `@javascript.name`. Generation fails when an overload has none, or when two methods end up with the same JavaScript name. When a derived interface overloads an operation it inherits, the new operation needs its own name, and the inherited one keeps its name.

📄 **IDL · Describe a Bookshelf With Two Ways to Find**

```idl
interface Bookshelf {
    @javascript.name("findByCode")
    find(code: int32): string;
    @javascript.name("findByTitle")
    find(title: string): int32;
}
```

🟨 **TypeScript · Find a Book by Code and by Title**

```ts
const label: string = bookshelf.findByCode(7);
const length: number = bookshelf.findByTitle("Emma");
```

Your types may use the names of JavaScript globals, such as `Object`, `Map` or `Error`, because the generated code reaches the globals through `globalThis`. Only the names the module exports itself are taken: `PolyGlue`, `ServiceRegistry`, `ServiceType`, `ImplementableServiceType`, `ServiceObservation`, `PolyGlueError`, `PolyGlueStatus`, `PolyGlueDate` and `PolyGlueTimestamp`.

## 🚀 Next Steps

- [IDL feature guide](../idl-feature-guide.md): every IDL construct with examples.
- [Cross-layer calls](../cross-layer-calls.md): share services between C++ and platform languages.
- [Configuration](../configuration.md): module YAML and command line reference.
- [Getting started](../getting-started.md): your first PolyGlue module.
