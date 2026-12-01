# IDL feature guide

This page lists everything you can write in a PolyGlue IDL file. Each section shows the IDL, the languages that generate it today, and how the generated code looks in C++, Swift and Kotlin. The other languages have their own pages: [C](languages/c.md), [Objective-C](languages/objective-c.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).

## How to read the examples

Every example belongs to a module named `demo`.

```yaml
module:
  name: demo
sources: [demo.idl]
targets:
  cpp: {}
  swift: {}
  kotlin: {}
```

The C++ code lives in `namespace demo` and the Kotlin code in the package `polyglue.generated.demo`. The examples call an interface named `Store`, implemented in C++ and created by a static factory, as [Getting started](getting-started.md) shows:

```idl
interface Store +cpp {
    static create(): Store;
}
```

```cpp
auto store = demo::Store::create();
```

```swift
let store = try Store.create()
```

```kotlin
val store = Store.create()
```

The examples leave out the factory and show only the operations that each section adds.

## Which language has what

| Feature | C | C++ | Swift | Kotlin | Objective-C | Dart | JavaScript |
| --- | --- | --- | --- | --- | --- | --- | --- |
| [Numbers and booleans](#numbers-and-booleans) | yes | yes | yes | yes | yes | yes | yes |
| [Text and bytes](#text-and-bytes) | yes | yes | yes | yes | yes | yes | yes |
| [Records and default values](#records-and-default-values) | yes | yes | yes | yes | yes | yes | yes |
| [Enums](#enums) | yes | yes | yes | yes | yes | yes | yes |
| [Flags](#flags) | yes | yes | yes | yes | yes | yes | yes |
| [Optional values](#optional-values) | yes | yes | yes | yes | yes | yes | yes |
| [Arrays and lists](#arrays-and-lists) of numbers, text and bytes | yes | yes | yes | yes | yes | yes | yes |
| [Interfaces](#interfaces) | yes | yes | yes | yes | yes | yes | yes |
| [Implementation markers and static factories](#implementation-markers-and-static-factories) | yes | yes | yes | yes | yes | no | yes |
| [Service slots](#service-slots) | yes | yes | yes | yes | yes | yes | yes |
| [Async operations](#async-operations) | yes | yes | yes | yes | yes | yes | yes |
| [Results](#results) | yes | yes | yes | yes | yes | yes | yes |
| [Lists of records and enums](#lists-of-records-and-enums) | yes | yes | yes | yes | yes | yes | yes |
| [Sets and maps](#sets-and-maps) | yes | yes | yes | yes | yes | yes | yes |
| [Variants](#variants) | yes | yes | yes | yes | yes | yes | yes |
| [Date and time](#date-and-time) | yes | yes | yes | yes | yes | yes | yes |
| [Constants](#constants) | yes | yes | yes | yes | yes | yes | yes |
| [Interfaces as values](#interfaces-as-values) | yes | yes | arguments and results | arguments and results | arguments and results | no | arguments and results |
| [Inheritance](#inheritance) | yes | yes | yes | yes | yes | no | yes |
| [Overloads](#overloads) | yes | yes | yes | yes | with `@objc.name` | yes | with `@javascript.name` |
| [Generic records](#generic-records) | yes | yes | yes | yes | yes | yes | yes |
| [Callbacks](#callbacks) | yes | yes | yes | yes | yes | yes | yes |
| [Streams](#streams) | yes | yes | elements without references | synchronous results | no | no | scalars, enums, flags, uuids and records of them |
| [Buffers](#buffers) | yes | yes | no | no | no | no | no |
| [Cancellation](#cancellation) | yes | yes | yes | yes | yes | no | `AbortSignal` |
| [Custom names](#custom-names) | yes | yes | yes | yes | yes | yes | yes |
| [Imports](#files-modules-and-imports) | yes | yes | yes | yes | yes | yes | yes |

Each "no" is planned work. If a module uses a feature that a declared target does not generate, `polyglue validate` and `polyglue generate` stop with `NATIVE_UNSUPPORTED` and write nothing.

## Files, modules and imports

An IDL file holds declarations. It has no module line, because `module.yaml` decides which module a file belongs to. All files of a module see each other's declarations.

```idl
// demo.idl
record Point {
    x: int32;
    y: int32;
}
```

Another module imports a declaration by module name and declaration name. Its `module.yaml` must list `demo` under `dependencies`.

```idl
import demo.Point;
import demo.{Point, Size};
import demo.Point as Location;
```

In Swift the importing module writes `import` with the dependency's Swift module name, `targets.swift.module`, and names its types through it, such as `AppDomain.User`. See [the Swift guide](languages/swift.md#several-modules).

In JavaScript the importing module imports the dependency's JavaScript module from `targets.wasm.module`, and both modules share one WebAssembly instance. See [the JavaScript guide](languages/javascript.md#modules).

In Dart the importing package depends on the dependency's package and both share one `polyglue_support` package. See [the Dart guide](languages/dart.md#several-modules).

Comments use `//` and `/* */`. A `///` comment documents the next declaration, see [Documentation and deprecation](#documentation-and-deprecation). See [Configuration](configuration.md#several-modules) for modules that depend on each other.

## Numbers and booleans

| IDL | C++ | Swift | Kotlin |
| --- | --- | --- | --- |
| `bool` | `bool` | `Bool` | `Boolean` |
| `int8`, `int16`, `int32`, `int64` | `int8_t` to `int64_t` | `Int8` to `Int64` | `Byte`, `Short`, `Int`, `Long` |
| `uint8`, `uint16`, `uint32`, `uint64` | `uint8_t` to `uint64_t` | `UInt8` to `UInt64` | `UByte`, `UShort`, `UInt`, `ULong` |
| `float32` | `float` | `Float` | `Float` |
| `float64` | `double` | `Double` | `Double` |
| `void` (result only) | `void` | no value | `Unit` |

```idl
interface Store {
    setLimit(value: uint32): void;
    ratio(): float64;
}
```

```cpp
store->setLimit(42);
double ratio = store->ratio();
```

```swift
try store.setLimit(value: 42)
let ratio = try store.ratio()
```

```kotlin
store.setLimit(42u)
val ratio = store.ratio()
```

Every value keeps its exact width and sign in every language. Integers are never silently converted.

## Text and bytes

`string` is UTF-8 text. `bytes` is binary data.

```idl
interface Store {
    rename(name: string): string;
    checksum(data: bytes): bytes;
}
```

| IDL | C++ | Swift | Kotlin |
| --- | --- | --- | --- |
| `string` | `std::string` | `String` | `String` |
| `bytes` | `std::vector<std::uint8_t>` | `Data` | `ByteArray` |

```cpp
std::string name = store->rename("draft");
```

```swift
let name = try store.rename(name: "draft")
let digest = try store.checksum(data: Data([1, 2, 3]))
```

```kotlin
val name = store.rename("draft")
val digest = store.checksum(byteArrayOf(1, 2, 3))
```

Each call copies the text or bytes, so the receiver owns its own value. Invalid UTF-8 is rejected with the invalid argument status, or the invalid descriptor status when a provider returns it.

## Records and default values

A record is a value with named fields. A field can have a default value.

```idl
record Settings {
    retries: int32 = 3;
    name: string = "main";
    verbose: bool;
}
```

```cpp
demo::Settings settings(true);
```

```swift
let settings = Settings(verbose: true)
```

```kotlin
val settings = Settings(verbose = true)
```

A C++ record is a struct, a Swift record is a struct and a Kotlin record is a data class. Fields without a default come first in the C++ constructor, and you must always give them.

## Enums

An enum is a closed set of named integer values.

```idl
enum Mode {
    Idle = 0,
    Busy = 1,
}
```

```cpp
demo::Mode mode = demo::Mode::Busy;
```

```swift
let mode = Mode.busy
```

```kotlin
val mode = Mode.Busy
val decoded = Mode.fromRawValue(1)
```

A value that is not in the enum is rejected when it crosses between languages.

## Flags

Flags are a set of bits that can be combined.

```idl
flags Access {
    Read = 1,
    Write = 2,
}
```

```cpp
auto access = demo::Access::Read | demo::Access::Write;
```

```swift
let access: Access = [.read, .write]
```

```kotlin
val access = Access.Read or Access.Write
```

Unknown bits are rejected. `fromBits` (C++, Kotlin) checks a raw mask before you use it.

## Optional values

`optional<T>` is a value that may be missing.

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

```cpp
std::optional<int32_t> count = store->find(std::nullopt);
```

```swift
let count = try store.find(key: nil)
```

```kotlin
val count = store.find(null)
```

A missing value and an empty value stay different: `nil` is not `""`.

## Arrays and lists

`array<T>` and `list<T>` are ordered sequences. Use `array` for numbers and booleans that you process in bulk, and `list` for everything else.

```idl
interface Store {
    sum(values: array<int32>): int64;
    tags(names: list<string>): list<string>;
}
```

| IDL | C++ | Swift | Kotlin |
| --- | --- | --- | --- |
| `array<int32>` | `std::vector<int32_t>` | `ContiguousArray<Int32>` | `IntArray` |
| `list<int32>` | `std::vector<int32_t>` | `[Int32]` | `List<Int>` |
| `list<string>` | `std::vector<std::string>` | `[String]` | `List<String>` |
| `list<bytes>` | `std::vector<std::vector<std::uint8_t>>` | `[Data]` | `List<ByteArray>` |

```cpp
auto total = store->sum({1, 2, 3});
```

```swift
let total = try store.sum(values: [1, 2, 3])
let tags = try store.tags(names: ["new", "sale"])
```

```kotlin
val total = store.sum(intArrayOf(1, 2, 3))
val tags = store.tags(listOf("new", "sale"))
```

## Interfaces

An interface is a set of operations. One language implements it and other languages call it.

```idl
interface Store {
    count(): int32;
    reset(): void;
}
```

Implement it in C++ by deriving from the generated class:

```cpp
class MemoryStore final : public demo::Store {
   public:
    int32_t count() override { return 3; }
    void reset() override {}
};
```

Implement it in Swift by conforming to the generated protocol:

```swift
final class MemoryStore: Store, Sendable {
    func count() throws -> Int32 { 3 }
    func reset() throws {}
}
```

Implement it in Kotlin by implementing the generated interface:

```kotlin
class MemoryStore : Store {
    override fun count(): Int = 3
    override fun reset() {}
}
```

Pass the implementation to another language as an ordinary [interface value](#interfaces-as-values), create it with a [static factory](#implementation-markers-and-static-factories) or share it through its [service slot](#service-slots). A Swift or Kotlin operation can throw `PolyGlueRuntimeError` with a status, and a C++ operation can throw `polyglue::RuntimeError`. The caller receives the same status.

## Implementation markers and static factories

Markers after the interface name say which languages implement it, as in Djinni and pyDjinni: `+c`, `+cpp`, `+swift`, `+objc`, `+kotlin`, `+dart` and `+js`. A marked language can implement the interface. Every other language only calls it: Swift gets a final class, Kotlin a sealed interface, Dart an abstract final class, Objective-C a class whose class methods are the static operations and C++ a class that only the generated proxy can derive from. An interface without markers can be implemented in any language.

```idl
interface Greeter +cpp {
    static create(prefix: string): Greeter;
    greet(name: string): string;
}

interface Listener +cpp +kotlin +swift {
    onGreeting(text: string): void;
}
```

A `static` operation belongs to the interface and is allowed only on an interface marked `+cpp` or `+c`. C++ declares it in the generated class and you define it:

```cpp
std::shared_ptr<demo::Greeter> demo::Greeter::create(std::string prefix) {
    return std::make_shared<CppGreeter>(std::move(prefix));
}
```

Compile the generated `polyglue-native.cpp` with your C++ code. Every other language calls the type directly, with no registration:

```swift
let greeter = try Greeter.create(prefix: "Hello")
```

```kotlin
Greeter.create("Hello").use { greeter -> greeter.greet("Ana") }
```

```objc
PolyGlueDemoGreeter *greeter = [PolyGlueDemoGreeter create:@"Hello" error:&error];
```

```js
const { Greeter } = await loadBindings(createModule);
const greeter = Greeter.create("Hello");
```

```dart
final greeter = Greeter.create('Hello');
greeter.greet('Ana');
greeter.close();
```

In Dart, a call-only interface is an `abstract final class`, and static operations use the bindings the isolate attached last.

## Service slots

Service slots are the other way to reach an implementation. A slot holds one instance for the whole app, shared by every platform. The language that implements the interface sets it, the last one set wins, and every language gets it from there. Service slots are not an IDL keyword: every interface has a slot. In Kotlin, Swift, Dart and C++, only a language that may implement the interface has `set`, while `get`, `observe`, `contains` and `clear` exist everywhere.

```cpp
polyglue::ServiceRegistry::set<demo::Store>(std::make_shared<MemoryStore>());
```

```swift
try ServiceRegistry.set(Store.self, MemoryStore())
```

```kotlin
ServiceRegistry.set(Store::class, MemoryStore())
```

Objective-C, Dart and JavaScript set and get services too, with `[PolyGlueDemoStoreService set:error:]`, `bindings.services.set<Store>(...)` and `bindings.services.set(Store, ...)`. Each language also has `clear`, `contains`, `notify` and `observe`. [Share services between layers](cross-layer-calls.md) implements and uses a media player service in every language.

## Async operations

An `async` operation returns later without blocking the caller.

```idl
interface Store {
    async load(id: int32): string;
}
```

C++ callers get a `polyglue::Future`. Wait with `get()` or `co_await`.

```cpp
std::string text = store->load(7).get();
```

A C++ implementation derives from the nested `Provider` class and completes a `Completion` when the work is done, from any thread.

```cpp
class MemoryStore final : public demo::Store::Provider {
   public:
    void load(int32_t id, polyglue::Completion<std::string> completion) override {
        completion.complete("item " + std::to_string(id));
    }
};
```

Swift uses `async throws` and Kotlin uses `suspend`.

```swift
let text = try await store.load(id: 7)
```

```kotlin
val text = store.load(7)
```

Cancelling the Swift task or the Kotlin coroutine asks the other side to stop. The other side may still finish its work.

In JavaScript an async operation returns a `Promise`, and a JavaScript implementation returns one. See [the JavaScript guide](languages/javascript.md#async-operations).

```ts
const value: bigint = await store.load(3n);
```

## Results

`Result<T, E>` returns either a value or an expected business error, such as a wrong password. Unexpected failures still use runtime errors.

```idl
enum LoadError {
    Missing = 1,
}

interface Store {
    load(id: int32): Result<string, LoadError>;
}
```

```cpp
auto outcome = store->load(7);

if (outcome.isSuccess()) {
    std::puts(outcome.value().c_str());
} else if (outcome.error() == demo::LoadError::Missing) {
    std::puts("missing");
}
```

```swift
switch try store.load(id: 7) {
case .success(let text):
    print(text)
case .failure(let error):
    print(error)
}
```

```kotlin
when (val outcome = store.load(7)) {
    is PolyGlueResult.Success -> println(outcome.value)
    is PolyGlueResult.Failure -> println(outcome.error)
}
```

A synchronous operation in C and C++ can also take a `Result` as a parameter, such as `score(points: Result<int32, Fault>): int32`. Other languages and other positions, such as record fields, lists and optionals, stop with `NATIVE_UNSUPPORTED`.

An implementation returns `polyglue::Result<std::string, demo::LoadError>::failure(demo::LoadError::Missing)` in C++, `.failure(.Missing)` in Swift and `PolyGlueResult.Failure(LoadError.Missing)` in Kotlin. In Swift an enum error becomes `Swift.Result`. Other error types use `PolyGlueResult`.

## Lists of records and enums

C, C++, Swift and Objective-C also accept lists of records, interface references, enums, flags, optional values and nested lists. Objective-C uses `NSArray`, with `NSNull` for an absent element. Dart accepts the same lists except lists of interface references and of records that hold them, as read-only `List` values with `null` for an absent element. JavaScript accepts the same lists as Dart, as read-only arrays with `null` for an absent element.

```idl
record Item {
    id: int32;
}

interface Store {
    items(): list<Item>;
}
```

```cpp
std::vector<demo::Item> items = store->items();
```

```swift
let items: [Item] = try store.items()
```

## Sets and maps

`set<K>` holds unique keys and `map<K, V>` maps keys to values. Keys are numbers, booleans and strings.

```idl
interface Store {
    count(tags: set<string>): map<string, int32>;
}
```

```cpp
std::map<std::string, int32_t> counts = store->count({"new", "sale"});
```

```swift
let counts = try store.count(tags: ["new", "sale"])
```

```kotlin
val counts = store.count(setOf("new", "sale"))
```

```ts
const counts: ReadonlyMap<string, number> = store.count(new Set(["new", "sale"]));
```

Swift compares strings by their meaning, so a `string` element or key is a `PolyGlueTextKey` that keeps the exact characters. You can write it as a string literal. JavaScript takes a real `Set` or `Map`, with `bigint` for 64-bit keys.

## Variants

A variant holds exactly one of several cases. A case can carry a value.

```idl
variant Shape {
    Circle: float64;
    Square: float64;
    Empty;
}
```

```cpp
demo::Shape shape{demo::Shape::Circle{2.0}};

if (const auto* circle = std::get_if<demo::Shape::Circle>(&shape.value)) {
    double radius = circle->value;
}
```

## Date and time

`date` is a calendar day, `timestamp` is a point in time with microsecond precision and `duration` is a span of time with nanosecond precision.

```idl
interface Store {
    schedule(day: date, at: timestamp, wait: duration): timestamp;
}
```

| IDL | C++ |
| --- | --- |
| `date` | `std::chrono::year_month_day` |
| `timestamp` | `polyglue::Timestamp`, a `std::chrono::sys_time` in microseconds |
| `duration` | `std::chrono::nanoseconds` |
| `uuid` | `polyglue::Uuid`, 16 bytes in network order |

In Swift a variant is an `enum` with associated values, such as `.circle(2.0)` and `.empty`, and a `date`, `timestamp` and `duration` are the exact wrappers `PolyGlueDate`, `PolyGlueTimestamp` and `PolyGlueDuration`, which convert to and from `Date` and `Duration` without rounding. In Kotlin a variant is a `sealed class` with one subclass per case, such as `Shape.Circle(2.0)` and `Shape.Empty`, and a `date`, `timestamp` and `duration` are `java.time.LocalDate`, `Instant` and `Duration`. In Objective-C a variant is an immutable class with one factory per case and a `tag`, such as `[PolyGlueDemoShape circle:2.0]`, and a `date`, `timestamp` and `duration` are the support classes `PolyGlueDate`, `PolyGlueTimestamp` and `PolyGlueDuration`, which Swift imports as `ObjcDate`, `ObjcTimestamp` and `ObjcDuration`. In Dart a variant is a `sealed class` with one `final class` per case, such as `ShapeCircle(2.0)` and `const ShapeEmpty()`, and a `date`, `timestamp` and `duration` are the exact wrappers `PolyGlueDate`, `PolyGlueTimestamp` and `PolyGlueDuration`, which convert to and from `DateTime` and `Duration` without rounding. In JavaScript a `date` is a `PolyGlueDate`, and a `timestamp` and a `duration` are exact `bigint` values. A variant is a frozen object tagged by its case, such as `{ tag: "Circle", value: 2 }`, built with `Shape.Circle(2)`.

## Constants

A constant is a named value shared by every language.

```idl
const MaxItems: int32 = 10;
const Greeting: string = "hello";
```

```cpp
static_assert(demo::MAX_ITEMS == 10);
```

```swift
precondition(maxItems == 10 && greeting == "hello")
```

```dart
assert(maxItems == 10 && greeting == 'hello');
```

## Interfaces as values

An interface can be a parameter, a result or a record field. The receiver gets a reference to the same implementation, not a copy.

```idl
interface Item {
    name(): string;
}

interface Store {
    find(id: int32): Item;
    describe(item: Item): string;
}
```

```cpp
std::shared_ptr<demo::Item> item = store->find(7);
std::string text = store->describe(item);
```

When C++ passes its own object and gets it back, it gets the original object.

Swift, Kotlin and JavaScript pass and receive interfaces directly in the arguments and results of their calls, such as a listener that C++ calls back:

```swift
let count = try greeter.announce(listener: SwiftListener(), name: "Ana")
```

```kotlin
val count = greeter.announce(KotlinListener(), "Ana")
```

```js
const count = greeter.announce({ onGreeting: (greeting) => console.log(greeting.text) }, "Ana");
```

An implementation in any language can take and return interfaces, such as a listener that receives a C++ object. An interface can also sit inside a record or an optional in every language, and Kotlin, Swift and Dart pass interfaces directly to and from async operations. This comes from [subscriptions.idl](../examples/subscriptions/subscriptions.idl).

```idl
record Subscription {
    topic: string;
    listener: Listener;
}

interface Hub +cpp {
    static create(): Hub;
    subscribe(subscription: Subscription, fallback: optional<Listener>): int32;
    latest(): optional<Listener>;
}
```

```kotlin
Hub.create().use { hub ->
    hub.subscribe(Subscription("news", KotlinListener()), null)
    hub.latest()?.heard("direct")
}
```

Lists of interfaces and interfaces inside the values of async operations still need C or C++. Dart reads a record only when the interfaces inside it are ones Dart calls, because each reference it receives needs `close()`.

An interface with only static operations has no instances. Every language calls its operations on the type, such as `Setup.install()`, and it has no service slot. When Swift can also implement an interface, Swift calls its static operations through an enum named after it, such as `ClockStatics.system()`, because a Swift protocol cannot hold them. This comes from [mailbox.idl](../examples/mailbox/mailbox.idl).

## Inheritance

An interface can extend one other interface.

```idl
interface Animal {
    name(): string;
}

interface Dog : Animal {
    bark(): string;
}
```

```cpp
std::shared_ptr<demo::Animal> animal = dog;
std::shared_ptr<demo::Dog> again = demo::Dog::cast(animal);
```

`cast` returns the same implementation when it is a `Dog`, and an empty pointer otherwise.

In Swift a derived protocol refines its base protocol, a class C++ implements subclasses its base class, and a reference arrives as the most derived interface its implementation advertises, so `named as? Dog` works. See [the Swift guide](languages/swift.md#inheritance).

In Objective-C the protocol inherits the base protocol, and a class C++ implements subclasses its base class. `[DogService cast:animal error:&error]`, or `[Square cast:shape error:&error]` for a class, returns the same implementation or `nil`. See [the Objective-C guide](languages/objective-c.md#inheritance).

In JavaScript and TypeScript a derived interface extends its base, and `Dog.cast(named)` casts a reference down when its implementation advertises `Dog`. See [the JavaScript guide](languages/javascript.md#inheritance).

## Overloads

Operations can share a name when their parameter types differ. Dart, Objective-C and JavaScript have no overloads, so each overload needs its own `@dart.name`, `@objc.name` or `@javascript.name` there.

```idl
interface Store {
    put(value: int32): void;
    put(value: string): void;
}
```

```cpp
store->put(42);
store->put(std::string("text"));
```

```swift
try store.put(value: 42)
try store.put(value: "text")
```

```kotlin
store.put(42)
store.put("text")
```

## Generic records

A record can take type parameters. `specialize` gives one combination a name.

```idl
record Page<T> {
    items: list<T>;
    next: optional<string>;
}

specialize Page<int32> as NumberPage;
```

```cpp
demo::NumberPage page = store->first();
```

Objective-C has no generic classes, so each combination is its own class named after its types, such as `PageInt32` for `Page<int32>`.

Dart has no generic records either, so each combination is its own class named the same way, and `specialize` gives it a `typedef`, such as `typedef NumberPage = PageInt32;`.

In Swift each concrete instance is its own struct named after its types, such as `PageUser` for `Page<User>`, and `specialize` adds a `typealias`. See [the Swift guide](languages/swift.md#generic-records).

In JavaScript each concrete instance is its own class, such as `PageUser` for `Page<User>`, and a `specialize` alias exports the same class under its name. See [the JavaScript guide](languages/javascript.md#generic-records).

## Callbacks

A callback is a single function passed as a parameter.

```idl
callback Progress(done: int64, total: int64): bool;

interface Downloader {
    run(size: int64, progress: Progress): int64;
    keep(@ownership("retained") progress: Progress): void;
}
```

```cpp
downloader->run(100, [](int64_t done, int64_t total) { return done < total; });
```

By default the callee may only call the callback during the call. Mark the parameter `@ownership("retained")` to let the callee keep it, or `@ownership("one-shot")` to let it call the callback once later.

In Swift a callback is a closure. A scoped or one-shot callback cannot escape the call, and a retained one is `@escaping @Sendable`, so you pass a trailing closure such as `downloader.run(size: 100) { done, total in done < total }`. See [the Swift guide](languages/swift.md#callbacks).

In Kotlin a callback is a function type, so you pass a lambda such as `downloader.run(100) { done, total -> done < total }`, and an implementation that keeps a retained callback releases it by closing it as `AutoCloseable`.

In JavaScript a callback is a function. A function C++ passes to a JavaScript implementation works only during the call, unless the parameter is retained or one-shot. See [the JavaScript guide](languages/javascript.md#callbacks).

In Dart a callback is a function type, and other languages call a Dart function only while the isolate is calling into native code. A Dart implementation receives only scoped callbacks. See [the Dart guide](languages/dart.md#callbacks).

```dart
downloader.run(BigInt.from(100), (done, total) => done < total);
```

## Streams

`Stream<T>` delivers many values over time. The consumer asks for values and the producer sends them.

```idl
interface Sensor {
    readings(count: int32): Stream<float64>;
}
```

```cpp
auto subscription = sensor->readings(10).subscribe();

while (auto reading = subscription.next()) {
    std::printf("%f\n", *reading);
}
```

An implementation creates the stream with `create` and sends values from any thread. See [examples/native-streams](../examples/native-streams).

In Swift a stream is a `PolyGlueStream`, an `AsyncSequence` you read once with `for try await`, and cancelling the reading task cancels the stream. A Swift implementation returns `PolyGlueStream(sequence)`. See [the Swift guide](languages/swift.md#streams).

In JavaScript a stream is an `AsyncIterable`, so `for await` reads it, and leaving the loop early cancels it. See [the JavaScript guide](languages/javascript.md#streams).

## Buffers

Buffers pass large binary data without copying it.

- `DataView` is a read-only view that is valid only during the call.
- `MutableDataView` is a writable view that is valid only during the call.
- `DataRef` is a shared buffer that the receiver can keep.

```idl
interface Processor {
    checksum(data: DataView): uint32;
    invert(data: MutableDataView): void;
    keep(data: DataRef): void;
}
```

```cpp
std::vector<std::uint8_t> pixels(1024);
uint32_t sum = processor->checksum(pixels);
processor->invert(pixels);
```

`DataView` and `MutableDataView` map to `std::span`. `DataRef` maps to `polyglue::DataRef`. See [examples/native-buffers](../examples/native-buffers).

## Cancellation

A `CancellationToken` parameter lets the caller stop async work.

```idl
interface Downloads {
    async fetch(url: string, cancel: CancellationToken): bytes;
}
```

```cpp
polyglue::CancellationSource source;
auto download = downloads->fetch("file.bin", source.token());
source.cancel();
```

The implementation checks `cancel.requested()`. One source can cancel many operations.

In Swift the parameter is a `PolyGlueCancellationToken`, and a `PolyGlueCancellationSource` owns the right to cancel. `PolyGlueCancellationSource.withTaskCancellation` gives a token that the current task's cancellation cancels. Async methods are already cancelled with their task. See [the Swift guide](languages/swift.md#cancellation).

In JavaScript and TypeScript the parameter is an `AbortSignal`, and aborting it requests cancellation. See [the JavaScript guide](languages/javascript.md#cancellation).

In Objective-C the parameter is a `PolyGlueObjcCancellationToken`, and a `PolyGlueObjcCancellationSource` owns the right to cancel. A completion block has no cancel method, so every async method of a C++ object also has a `start` method, such as `startFetch:cancel:completion:`, that returns a `PolyGlueObjcAsyncCall` you can cancel. See [the Objective-C guide](languages/objective-c.md#cancellation).

## Custom names

`@c.name` changes the C symbol, and `@cpp.name` changes the C++ name. The IDL name stays the same for imports.

```idl
@cpp.name("AccountStore")
interface Store {
    @cpp.name("fetchAccount") find(id: uint64): string;
}
```

```cpp
auto account = store->fetchAccount(7);
```

Each language takes its own name annotation: `@swift.name`, `@objc.name`, `@kotlin.name`, `@dart.name`, and `@javascript.name` or `@typescript.name` for JavaScript and TypeScript, which must agree. The C names and the other languages do not change.

```idl
@kotlin.name("AccountStore") @swift.name("Accounts")
interface Store {
    @swift.name("account(for:)") @objc.selector("accountFor:error:") find(id: uint64): string;
    move(@swift.label("_") id: uint64, @swift.label("to") folder: string): void;
}
```

```swift
let account = try accounts.account(for: 7)
try accounts.move(7, to: "archive")
```

- A Swift name on an operation may list its argument labels, such as `account(for:)`, with one label per parameter. `_` omits a label. `@swift.label` names one label, and it must agree with the labels of `@swift.name`. `targets.swift.argument_labels.policy` sets the labels of everything else, see [Configuration](configuration.md#target-settings).
- `@objc.selector` gives the whole Objective-C selector, one keyword for every parameter, including the result, `error:` and `completion:` parameters the method has.

## Documentation and deprecation

A `///` comment documents the next declaration, field, enum member or operation. Every language gets it in its own format: Doxygen in C and C++, DocC in Swift, KDoc in Kotlin, dartdoc in Dart and JSDoc in TypeScript.

`@deprecated("message")` marks a record, variant, enum, flags, interface, callback or constant. C++ gets `[[deprecated]]`, Swift `@available(*, deprecated)`, Kotlin and Dart `@Deprecated` and TypeScript a `@deprecated` JSDoc tag, so your compiler warns where your code uses it. The generated C++, Kotlin and Dart code does not warn about its own uses. Swift has no way to silence one file, so the generated Swift module warns about its own uses too. If you build it with `-warnings-as-errors`, add `-Wwarning DeprecatedDeclaration` to keep those warnings. C and Objective-C keep the message as a `@deprecated` documentation tag, because every language's glue includes the C header.

```idl
/// A customer account.
@deprecated("Use Customer")
record Account {
    /// The display name.
    name: string;
}
```

## Not generated yet

These IDL forms are accepted by the parser but no language generates them yet. Using them stops generation with `NATIVE_UNSUPPORTED`.

- Async `static` operations
- `WeakRef<T>` on the managed targets, and in lists, sets, maps, results, streams and async operations on C and C++. C and C++ pass it as a parameter, result, record field or optional value. See the [C](languages/c.md#weak-references) and [C++](languages/cpp.md#weak-references) guides
- `private` records, enums, variants and interfaces. A `private` constant already works as a field default.

## Next steps

- [Getting started](getting-started.md)
- [Share services between layers](cross-layer-calls.md)
- [Configuration](configuration.md)
- Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Kotlin](languages/kotlin.md), [Objective-C](languages/objective-c.md), [Dart](languages/dart.md) and [JavaScript](languages/javascript.md)
