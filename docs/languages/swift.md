# PolyGlue for Swift

PolyGlue generates Swift protocols, structs and enums for your IDL, plus the bridge to the shared C layer. A Swift app on iOS or macOS can call services written in C++ and can provide services that C++ calls. This page shows how to build the generated code, call and implement interfaces, use service slots and use each IDL feature in Swift.

## Generate and build

Generate Swift for the app and C++ for the core that links the PolyGlue runtime.

```bash
polyglue generate --config module.yaml --target swift --output generated/swift
polyglue generate --config module.yaml --target cpp --output generated/cpp
```

The Swift folder contains:

- `polyglue-native.swift`: the generated Swift API.
- `native-abi/module.modulemap`: a Clang module named `PolyGlueNativeABI` for the shared C layer.
- `support/swift/`: PolyGlue Swift helpers such as `ServiceRegistry` and `PolyGlueRuntimeError`. The helpers only generated code uses live in the internal `PolyGlueSupport` namespace, so your IDL types can use any other name. Only the public helpers, such as `ServiceRegistry`, `PolyGlueRuntimeError`, `PolyGlueStatus` and `PolyGlueTextKey`, are reserved.
- `support/c/include/`: the C headers the module map uses.

Build the C++ core and the PolyGlue runtime with CMake, as the [C++ guide](cpp.md#generate-and-build) shows. Then compile the generated Swift and the Swift support files into one Swift module. With `swiftc`, as the CI workflow does:

```bash
swiftc -swift-version 6 -parse-as-library -module-name DemoBindings \
    -I generated/swift/native-abi -Xcc -Igenerated/swift/support/c/include \
    -emit-module -emit-library -static \
    generated/swift/polyglue-native.swift generated/swift/support/swift/*.swift \
    -o libDemoBindings.a
```

In Xcode, put the same files in a framework or Swift package target, add `generated/swift/native-abi` and `generated/swift/support/c/include` to the import and header search paths, and link the C++ library and the runtime library. Your app imports the module:

```swift
import DemoBindings
```

The full working build is the "Service registry" step in [.github/workflows/swift.yml](../../.github/workflows/swift.yml).

## Create and call C++ objects

An interface marked `+cpp` is implemented in C++. Swift sees a final class: it can call it but not implement it. A `static` factory is a static method on that class, so you create the object on the type itself, with no registration. Swift releases the object when the last reference goes away.

```swift
let greeter = try Greeter.create(prefix: "Hello")
let greeting = try greeter.greet(name: "Ana")
_ = try greeter.announce(listener: SwiftGreetingListener(), name: "Bia")
```

An interface marked `+swift` is a protocol that Swift implements. Pass a `Sendable` implementation as an ordinary argument, and C++ calls it back. A Swift implementation can take and return interfaces: it receives a C++ object as an ordinary value, and a value it returns stays alive until C++ has taken it. Async operations take and return interfaces directly, on protocols and on call-only classes, and an interface Swift passes stays alive until the operation completes. This code comes from [examples/greetings](../../examples/greetings).

When Swift can also implement an interface, such as `interface Clock +cpp +swift`, it is a protocol, and a Swift protocol cannot hold static methods. Its static operations are in an enum named after it: `try ClockStatics.system()`. An interface with only static operations is a caseless enum, such as `try Setup.install()`, with no instances or service slot. This comes from [examples/mailbox](../../examples/mailbox).

An interface can also sit inside a record or an optional, in arguments and results. Swift keeps the objects in a record you pass alive until the call returns, and releases the objects in a returned record when the last reference goes away. This code comes from [examples/subscriptions](../../examples/subscriptions).

```swift
let hub = try Hub.create()
_ = try hub.subscribe(subscription: Subscription(topic: "news", listener: SwiftListener()), fallback: nil)
try hub.latest()?.heard(topic: "direct")
```

## Get a service

Every interface has one service slot for the whole app. The C++ core sets its services when it starts. After that, Swift gets them by protocol.

```swift
let store = try ServiceRegistry.get(Store.self)
let total = try store.count()
```

`store` is a normal Swift object. Each call goes to the implementation that is in the slot at that moment, in C++ or any other language. You can call `get` before any layer sets the service. A call made while the slot is empty throws `PolyGlueRuntimeError` with the status `.missingService`. Swift releases the service when the last reference to it goes away.

## Provide a service

Implement the generated protocol and set it. The implementation must be `Sendable`, because other languages can call it from their threads.

```idl
interface Store {
    count(): int32;
}
```

```swift
final class MemoryStore: Store, Sendable {
    func count() throws -> Int32 { 3 }
}

try ServiceRegistry.set(Store.self, MemoryStore())
```

The last set wins. When another layer sets a `Store` later, every caller reaches that one. `try ServiceRegistry.clear(Store.self)` empties the slot and never brings back an earlier implementation. `try ServiceRegistry.contains(Store.self)` tells you whether the slot holds an implementation right now.

A type with async operations that must run on the main thread can be `@MainActor`. Its async operations then run on the main actor. A synchronous service is called on the caller's thread, so it guards its own state with a lock instead.

## Observe a service

Read a service's data through its methods. The implementation owns that data and protects it with its own lock, such as a `Mutex`. After the data changes, tell the observers.

```swift
try ServiceRegistry.notify(Store.self)
```

`observe` returns an `AsyncStream`. It yields once at the start, so you can show the current data at once, and again after every set, clear and notify. Several changes can arrive as one element. Stop the loop to stop observing.

```swift
for await _ in try ServiceRegistry.observe(Store.self) {
    if try ServiceRegistry.contains(Store.self) {
        print(try store.count())
    }
}
```

[Share services between layers](../cross-layer-calls.md#swift) implements a media player with `AVAudioPlayer` and a `Mutex`, and C++ controls it.

## Errors

Every generated operation `throws`. A failure in the other language arrives as `PolyGlueRuntimeError`, and its `status` tells you what happened.

```swift
do {
    _ = try store.count()
} catch let error as PolyGlueRuntimeError {
    print(error.status == .missingService)
}
```

Its `status` is a `PolyGlueStatus`, such as `.missingService` or `.invalidArgument`. Throw `PolyGlueRuntimeError(.invalidState)` from your implementation to report a specific status. Any other error becomes `.providerFailed`.

## Types

| IDL | Swift |
| --- | --- |
| `bool` | `Bool` |
| `int8` to `int64` | `Int8` to `Int64` |
| `uint8` to `uint64` | `UInt8` to `UInt64` |
| `float32`, `float64` | `Float`, `Double` |
| `string` | `String` |
| `bytes` | `Data` |
| `optional<T>` | `T?` |
| `array<T>` | `ContiguousArray<T>` |
| `list<T>` | `[T]` |
| `set<T>` | `Set<T>`, with `PolyGlueTextKey` for `string` elements |
| `map<K, V>` | `[K: V]`, with `PolyGlueTextKey` for `string` keys |
| record | `struct` |
| enum | `enum` with `Int32` raw values and camelCase cases |
| flags | `OptionSet` with a `UInt32` raw value and camelCase members |
| variant | `enum` with associated values |
| `date` | `PolyGlueDate` |
| `timestamp` | `PolyGlueTimestamp` |
| `duration` | `PolyGlueDuration` |
| interface | `protocol` |
| `Result<T, E>` | `Swift.Result<T, E>` when `E` is an enum, otherwise `PolyGlueResult<T, E>` |

## Features

The [IDL feature guide](../idl-feature-guide.md) explains each feature with the same IDL.

### Records and default values

```idl
record Settings {
    retries: int32 = 3;
    verbose: bool;
}
```

```swift
let settings = Settings(verbose: true)
let custom = Settings(retries: 5, verbose: false)
```

Records are immutable structs. Fields with a default can be left out.

### Text and bytes

```idl
interface Files {
    read(path: string): bytes;
}
```

```swift
let data: Data = try files.read(path: "notes.txt")
```

Text crosses as UTF-8 and keeps every character, including embedded NUL. Each call copies the data.

### Enums

```idl
enum Mode { Idle = 0, Busy = 1 }
```

```swift
let mode = Mode.busy
let raw = mode.rawValue
```

Cases are camelCase, so `Busy` becomes `.busy`. An unknown value from the other side fails the call instead of creating an invalid enum.

### Flags

```idl
flags Access { Read = 1, Write = 2 }
```

```swift
let access: Access = [.read, .write]
let canWrite = access.contains(.write)
```

Members are camelCase, like enum cases.

### Variants

```idl
variant Reply {
    Found: Person;
    Missing: string;
    Nothing;
}
```

```swift
switch try timeline.lookup(id: 1) {
case .found(let person):
    print(person.name)
case .missing(let reason):
    print(reason)
case .nothing:
    break
}
```

A variant is an `enum` whose cases carry their payload. A tag the other side does not know fails the call with `.invalidDescriptor`.

### Dates, timestamps and durations

```idl
record Event {
    day: date;
    at: timestamp;
    length: duration;
}
```

```swift
let event = Event(day: try PolyGlueDate(year: 2024, month: 2, day: 29), at: try PolyGlueTimestamp(Date()), length: try PolyGlueDuration(.seconds(90)))
let when: Date = event.at.date
let length: Duration = event.length.duration
```

Each type is a small exact wrapper. `PolyGlueDate` is a calendar day from year 1 to 9999 without time zone, so a date never moves to another day. `PolyGlueTimestamp` keeps UTC microseconds and `PolyGlueDuration` keeps nanoseconds. A conversion that would lose precision fails with `.precisionLoss`, and an invalid or out-of-range value fails with `.conversionFailed`.

### Optional values

```idl
interface Catalog {
    find(key: optional<string>): optional<int32>;
}
```

```swift
let missing = try catalog.find(key: nil)
let found = try catalog.find(key: "apple")
```

### Arrays and lists

```idl
interface Stats {
    sum(values: array<int32>): int64;
    names(ids: list<uint64>): list<string>;
}
```

```swift
let total = try stats.sum(values: [1, 2, 3])
let names = try stats.names(ids: [1, 2])
```

Use `array` for numbers you process in bulk and `list` for everything else.

Lists can also hold records, enums, flags, optionals, other lists and interfaces. This comes from [examples/apple/collections](../../examples/apple/collections).

```idl
record Point {
    x: int32;
    y: int32;
}

interface Listener +cpp +swift {
    heard(shape: Shape): int32;
}

interface Canvas +cpp {
    static create(): Canvas;
    total(points: list<Point>): int64;
    modes(input: list<Mode>): list<Mode>;
    grid(rounds: list<list<int32>>, names: list<optional<string>>): list<list<Point>>;
    notify(listeners: list<Listener>, shape: Shape): int32;
}
```

```swift
let canvas = try Canvas.create()
let sum = try canvas.total(points: [Point(x: 1, y: 2), Point(x: 3, y: 4)])
let reversed = try canvas.modes(input: [.pending, .active])
let grid = try canvas.grid(rounds: [[1, 2], [3]], names: ["a", nil])
let heard = try canvas.notify(listeners: [SwiftListener(), SwiftListener()], shape: shape)
```

An enum element that the IDL does not declare, or a flags element with an unknown bit, fails the call. Swift reports `.invalidArgument` when it sends such an element and `.invalidDescriptor` when it receives one. When one element of a list cannot be converted, the whole call fails and nothing of the list is kept.

### Sets and maps

A set becomes a Swift `Set` and a map a Swift dictionary. They work as arguments and results, inside records, lists and optionals, and as values of other maps.

```idl
record Shelf {
    labels: set<string>;
    counts: map<string, int64>;
    tags: map<int32, Tag>;
}

interface Keys +cpp {
    static create(): Keys;
    words(input: set<string>): set<string>;
    totals(input: map<string, int64>): map<string, int64>;
}
```

```swift
let keys = try Keys.create()
let words = try keys.words(input: ["a", "ç"])
let totals = try keys.totals(input: ["one": 1])
```

Swift compares strings by their meaning, so `"\u{E9}"` and `"e\u{301}"` are equal `String` values. PolyGlue compares keys by their exact characters, like every other language, so a `string` element or key is a `PolyGlueTextKey`. You can write it as a string literal, and its `text` property gives the `String` back. Two keys that only look alike stay two keys.

```swift
let accents: [PolyGlueTextKey: Int32] = [PolyGlueTextKey("\u{E9}"): 1, PolyGlueTextKey("e\u{301}"): 2]
precondition(accents.count == 2)
```

A set or map with two equal keys fails the call with `.invalidArgument`, and nothing is merged.

### Overloads

Operations with the same name are allowed when their argument labels or types differ. Swift calls the right one from the labels and types.

```idl
interface Keys +cpp {
    find(id: int32): string;
    find(name: string): int32;
}
```

```swift
let text = try keys.find(id: 42)
let length = try keys.find(name: "four")
```

The labels are the IDL parameter names, and two overloads always differ in their parameter types, so Swift can always tell them apart.

### Constants

Public constants become `let` values in camelCase. Their values are exact, including the int64 limits, the bits of every float and `-0.0`.

```idl
const MaxItems: uint32 = 128;
const Smallest: int64 = -9223372036854775808;
const Primes: list<int32> = [2, 3, 5, 7];
const DefaultMode: Mode = Mode.Active;
```

```swift
precondition(maxItems == 128 && smallest == Int64.min)
precondition(primes == [2, 3, 5, 7] && defaultMode == .active)
```

A list constant is a Swift value, so changing a copy never changes the constant.

### Async operations

```idl
interface Loader {
    async load(id: int32): string;
}
```

```swift
let text = try await loader.load(id: 7)
```

An async protocol is `Sendable`. To implement it, write an `async throws` method:

```swift
final class DiskLoader: Loader {
    func load(id: Int32) async throws -> String {
        "item \(id)"
    }
}
```

Cancelling the Swift task asks the other side to stop and throws `CancellationError` when cancellation wins.

### Results

```idl
enum LoginError { InvalidCredentials = 1 }

interface Auth {
    login(user: string, password: string): Result<string, LoginError>;
}
```

```swift
switch try auth.login(user: "ana", password: "secret") {
case .success(let token):
    print(token)
case .failure(.invalidCredentials):
    print("wrong password")
}
```

`try` handles runtime failures. The `Result` carries business errors.

### Custom names

`@c.name` changes the shared C symbol and has no visible effect in Swift. `@swift.name` and `@swift.label` are accepted in IDL but not applied yet.

## Not available yet

These IDL features stop Swift generation with `NATIVE_UNSUPPORTED`:

- Interfaces inside the values of async operations, and overloads across inheritance
- Generic records
- Callbacks and streams
- `DataView`, `MutableDataView` and `DataRef`
- `CancellationToken`
- Imports from other modules
- `uuid`, async `static` operations, `WeakRef` and `private` declarations

## Next steps

- [Getting started](../getting-started.md)
- [Share services between layers](../cross-layer-calls.md)
- [IDL feature guide](../idl-feature-guide.md)
- Runnable examples: [examples/apple/registry](../../examples/apple/registry), [examples/apple/async](../../examples/apple/async) and the other folders in [examples/apple](../../examples/apple).
