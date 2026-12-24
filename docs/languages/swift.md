# 🍎 PolyGlue for Swift

PolyGlue generates Swift protocols, structs and enums for your IDL, plus the bridge to the shared C layer. A Swift app on iOS or macOS can call services written in C++ and can provide services that C++ calls. This page shows how to build the generated code, call and implement interfaces, use service slots and use each IDL feature in Swift.

## 🛠️ Generate and Build

Generate Swift for the app and C++ for the core that links the PolyGlue runtime.

💻 **Shell · Generate the Swift and C++ Code**

```bash
polyglue generate --config module.yaml --target swift --output generated/swift
polyglue generate --config module.yaml --target cpp --output generated/cpp
```

The Swift folder contains:

- `Package.swift`: a Swift package with one library product, named after the Swift module. A module that imports another module or has [Swift adapters](../external-types.md#-build-a-swift-module-with-adapters) has none.
- `demo.swift`: the generated Swift API.
- `native-abi/`: the module's C header and a Clang module map. Both are named after the Swift module's ABI module, such as `DemoNativeABI.h` and `DemoNativeABI`, so no Swift module name hides a system header.
- `support/swift/`: the PolyGlue Swift support, such as `ServiceRegistry` and `PolyGlueRuntimeError`. It is compiled as a module named `PolyGlue`.
- `support/c/include/`: the C headers. They hold their own Clang module, `polyglue`, so every generated module shares the same C types.
- `support/core/`: the PolyGlue runtime, which the package compiles.

The Swift module name is `targets.swift.module`, by default the module name in PascalCase. Set it in `module.yaml`, because the package, the header and every `import` use it. When another module imports this one, the name must differ from the names of its types, because Swift would read `Shop.Order` as a member of a type `Shop`. PolyGlue reports that as `SWIFT_NAME_COLLISION`.

📄 **YAML · Name the Swift Module**

```yaml
targets:
  swift:
    module: Demo
```

### 🛠️ Swift Package

Add the generated folder to your package as a local dependency and import the module. The package compiles the generated Swift, the PolyGlue support and the PolyGlue runtime, so your app links only its own C++ implementation, built with CMake as the [C++ guide](cpp.md#-generate-and-build) shows. [examples/greetings/swift/Package.swift](../../examples/greetings/swift/Package.swift) is a complete consumer.

🍎 **Swift · Describe the Swift Package**

```swift
// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "App",
    platforms: [.macOS(.v12)],
    dependencies: [
        .package(path: "generated/swift"),
    ],
    targets: [
        .executableTarget(
            name: "App",
            dependencies: [.product(name: "Demo", package: "swift")],
            linkerSettings: [.unsafeFlags(["-Lbuild/core", "-ldemo-core", "-lc++"])]
        ),
    ]
)
```

🍎 **Swift · Import the Generated Module**

```swift
import Demo
```

Your app imports only the generated module. It names `ServiceRegistry`, `PolyGlueRuntimeError` and the other public support types through it. Generated packages run on macOS 12, iOS 15, tvOS 15, watchOS 8, visionOS 1 and Mac Catalyst 15 or later. The conversion between `PolyGlueDuration` and `Swift.Duration` needs macOS 13, iOS 16, tvOS 16, watchOS 9 or Mac Catalyst 16. Build your C++ core with a matching deployment target. Do not run `swift build` inside the generated folder, because the files it writes there would stop the next generation.

### 🛠️ Without SwiftPM

With `swiftc`, compile the Swift support module once and the generated Swift into its own module. Both use the same `-package-name`, so the generated code reaches the support helpers while your code sees only the public API. Link the C++ core and the PolyGlue runtime library that CMake builds.

💻 **Shell · Build the Modules Without SwiftPM**

```bash
common="-swift-version 6 -package-name PolyGlue -I modules -I generated/swift/native-abi -Xcc -Igenerated/swift/support/c/include"
swiftc $common -parse-as-library -module-name PolyGlue -emit-module -emit-module-path modules/PolyGlue.swiftmodule \
    -emit-library -static generated/swift/support/swift/*.swift -o modules/libPolyGlue.a
swiftc $common -parse-as-library -module-name Demo -emit-module -emit-module-path modules/Demo.swiftmodule \
    -emit-library -static generated/swift/demo.swift -o modules/libDemo.a
```

[examples/apple/swift-module.sh](../../examples/apple/swift-module.sh) runs these two steps and reads the module name from the bundle. When the IDL names Swift implementations, it also compiles their C declarations into `<Module>-implementations.o`, which the app links next to the libraries. The full working builds are in [.github/workflows/swift.yml](../../.github/workflows/swift.yml).

### 📥 Several Modules

A module that imports another module's declarations imports its Swift module and names its types through it, such as `AppDomain.User`. Compile the imported module first, then the importing one with the imported module's `native-abi` on the import path. A module that imports another one gets no `Package.swift` yet, because the two modules must share one `PolyGlue` support module, so build them with `swiftc`. This comes from [examples/apple/modules](../../examples/apple/modules).

💻 **Shell · Build Two Modules in Order**

```bash
sh examples/apple/swift-module.sh generated/domain-swift modules
sh examples/apple/swift-module.sh generated/repository-swift modules -I generated/domain-swift/native-abi
```

🍎 **Swift · Use Users From Two Modules**

```swift
import AppDomain
import AppRepository

let users = try Users.create(clock: SwiftClock())
let user = try users.find(id: 7)
_ = try users.save(account: Account(owner: user, role: .admin))
```

## 🔌 Create and Call C++ Objects

An interface marked `+cpp` is implemented in C++. Swift sees a final class: it can call it but not implement it. A `static` factory is a static method on that class, so you create the object on the type itself, with no registration. Swift releases the object when the last reference goes away.

🍎 **Swift · Create a Greeter and Greet Someone**

```swift
let greeter = try Greeter.create(prefix: "Hello")
let greeting = try greeter.greet(name: "Ana")
_ = try greeter.announce(listener: SwiftGreetingListener(), name: "Bia")
```

An interface marked `+swift` is a protocol that Swift implements. Pass a `Sendable` implementation as an ordinary argument, and C++ calls it back. A Swift implementation can take and return interfaces: it receives a C++ object as an ordinary value, and a value it returns stays alive until C++ has taken it. Async operations take and return interfaces directly, on protocols and on call-only classes, and an interface Swift passes stays alive until the operation completes. This code comes from [examples/greetings](../../examples/greetings).

When Swift can also implement an interface, such as `interface Clock +cpp +swift`, it is a protocol, and a Swift protocol cannot hold static methods. Its static operations are in an enum named after it: `try ClockStatics.system()`. An interface with only static operations is a caseless enum, such as `try CalculatorFixture.verify()`, with no instances or service slot. This comes from [examples/mailbox](../../examples/mailbox) and [examples/native/apple](../../examples/native/apple).

An interface can also sit inside a record or an optional, in arguments and results. Swift keeps the objects in a record you pass alive until the call returns, and releases the objects in a returned record when the last reference goes away. This code comes from [examples/subscriptions](../../examples/subscriptions).

🍎 **Swift · Subscribe a Reader to the News Feed**

```swift
let feed = try NewsFeed.create()
_ = try feed.subscribe(subscription: Subscription(topic: "news", reader: SwiftReader()), fallback: nil)
try feed.latest()?.read(topic: "direct")
```

## 🗂️ Get a Service

Every interface has one service slot for the whole app. The C++ core sets its services when it starts. After that, Swift gets them by protocol.

🍎 **Swift · Get the Store and Read Its Count**

```swift
let store = try ServiceRegistry.get(Store.self)
let total = try store.count()
```

`store` is a normal Swift object. Each call goes to the implementation that is in the slot at that moment, in C++ or any other language. You can call `get` before any layer sets the service. A call made while the slot is empty throws `PolyGlueRuntimeError` with the status `.missingService`. Swift releases the service when the last reference to it goes away.

## 🗂️ Provide a Service

Implement the generated protocol and set it. The implementation must be `Sendable`, because other languages can call it from their threads.

📄 **IDL · Describe a Store With a Count**

```idl
interface Store {
    count(): int32;
}
```

🍎 **Swift · Implement the Store in Memory**

```swift
final class MemoryStore: Store, Sendable {
    func count() throws -> Int32 { 3 }
}

try ServiceRegistry.set(Store.self, MemoryStore())
```

The last set wins. When another layer sets a `Store` later, every caller reaches that one. `try ServiceRegistry.clear(Store.self)` empties the slot and never brings back an earlier implementation. `try ServiceRegistry.contains(Store.self)` tells you whether the slot holds an implementation right now.

A type with async operations that must run on the main thread can be `@MainActor`. Its async operations then run on the main actor. A synchronous service is called on the caller's thread, so it guards its own state with a lock instead.

## 🗂️ Create a Service on First Use

Name your Swift class in the IDL, and PolyGlue creates it the first time any language calls through the empty slot. C++ can call it before any Swift code runs, and nobody sets it.

📄 **IDL · Name the Swift Device Name Class**

```idl
@swift.implementation("SwiftDeviceName")
interface DeviceName {
    name(): string;
}
```

🍎 **Swift · Implement the Device Name**

```swift
import Services

final class SwiftDeviceName: DeviceName, Sendable {
    func name() throws -> String {
        "My Mac"
    }
}
```

🟦 **C++ · Ask for the Device Name Before Swift Runs**

```cpp
auto name = polyglue::ServiceRegistry::get<services::DeviceName>()->name();
```

The class needs an `init()` without arguments, conforms to the interface and is `Sendable`. The generated package cannot name a class of your app, so generation also writes `implementations/<module>-implementations.swift`. Add that file to your app target. It creates each named class, so the compiler checks that the class exists and conforms. If you forget the file, the app does not link, and the linker names the missing creator, such as `services_device_name_create_swift`.

The generated `Package.swift` adds a C target, `<Module>Implementations`, that declares the named classes while the app loads. SwiftPM and Xcode link it for you. Without SwiftPM, compile `implementations/<module>-implementations.c` and link its object file directly, not from a static library, because the linker drops unused objects from libraries. [examples/apple/swift-module.sh](../../examples/apple/swift-module.sh) shows the command. [Create an implementation on first use](../cross-layer-calls.md#-create-an-implementation-on-first-use) has the rules.

## 🧵 Create on the Main Actor

A class that belongs to the user interface must be created on the main thread. Add `@swift.main_actor` below the class name, and PolyGlue creates the class there, even when a worker thread asks for it first.

📄 **IDL · Name a Main Actor Class**

```idl
@swift.implementation("SwiftStatusBar")
@swift.main_actor
interface StatusBar {
    title(): string;
}
```

🍎 **Swift · Implement the Status Bar**

```swift
import Services

@MainActor
final class SwiftStatusBar: StatusBar {
    private let text: String

    init() {
        text = "Ready"
    }

    nonisolated func title() throws -> String {
        text
    }
}
```

🟦 **C++ · Ask for the Status Bar From Any Thread**

```cpp
auto title = polyglue::ServiceRegistry::get<services::StatusBar>()->title();
```

Only the creation moves to the main thread. A synchronous operation still runs on the caller's thread, so it is `nonisolated` and reads only data that is safe to share. The first caller waits until the main thread created the class. The main thread may ask for the same service meanwhile, and then it creates the class itself. Never make the main thread wait for that caller, for example with a semaphore, because both would wait forever.

## 🗂️ Observe a Service

Read a service's data through its methods. The implementation owns that data and protects it with its own lock, such as an `NSLock`. A `Mutex` also works, but it needs iOS 18 or macOS 15. After the data changes, tell the observers.

🍎 **Swift · Tell Observers the Store Changed**

```swift
try ServiceRegistry.notify(Store.self)
```

`observe` returns an `AsyncStream`. It yields once at the start, so you can show the current data at once, and again after every set, clear and notify. Several changes can arrive as one element. Stop the loop to stop observing.

🍎 **Swift · Print the Count Whenever the Store Changes**

```swift
for await _ in try ServiceRegistry.observe(Store.self) {
    if try ServiceRegistry.contains(Store.self) {
        print(try store.count())
    }
}
```

[Call code across languages](../cross-layer-calls.md#-service-slots) shows services in every language, and [examples/player](../../examples/player) implements a media player with `AVAudioPlayer` and a `Mutex` that C++ controls.

## 🚨 Errors

Every generated operation `throws`. A failure in the other language arrives as `PolyGlueRuntimeError`, and its `status` tells you what happened. Its `details` hold the failing operation, the phase and the safe message the other side published, such as `greetings.Greeter.greet` and `A greeting needs a name`, and `description` returns that message. When a Swift implementation throws, the caller receives the operation it implements and `String(describing:)` of the error as the message.

🍎 **Swift · Catch a PolyGlue Error**

```swift
do {
    _ = try store.count()
} catch let error as PolyGlueRuntimeError {
    print(error.status == .missingService)
}
```

Its `status` is a `PolyGlueStatus`, such as `.missingService` or `.invalidArgument`. Throw `PolyGlueRuntimeError(.invalidState)` from your implementation to report a specific status. Any other error becomes `.providerFailed`.

## 🔢 Types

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
| `uuid` | `Foundation.UUID` |
| interface | `protocol` |
| `Result<T, E>` | `Swift.Result<T, E>` when `E` is an enum, otherwise `PolyGlueResult<T, E>` |

## ✨ Features

The [IDL feature guide](../idl-feature-guide.md) explains each feature with the same IDL.

### 📦 Records and Default Values

📄 **IDL · Describe Settings With a Default Retry Count**

```idl
record Settings {
    retries: int32 = 3;
    verbose: bool;
}
```

🍎 **Swift · Create Default and Custom Settings**

```swift
let settings = Settings(verbose: true)
let custom = Settings(retries: 5, verbose: false)
```

Records are immutable structs. Fields with a default can be left out.

Records, variants, enums and flags are `Hashable`, so you can compare them with `==` and keep them in a `Set` or as `Dictionary` keys. Two records are equal when every field is equal. Lists, maps, optionals and results compare their contents. Every NaN equals every other NaN, `0.0` differs from `-0.0`, and text compares by its exact Unicode scalars, so `"é"` written as one scalar differs from `"e"` plus an accent. Equal values always have the same hash. A record that holds an interface, a callback or a `PolyGlueData`, at any depth, is not `Hashable`, because those fields are references, not values.

🍎 **Swift · Keep Unique Settings in a Set**

```swift
let unique: Set<Settings> = [Settings(verbose: true), Settings(verbose: true)]
let same = Settings(verbose: true) == Settings(retries: 3, verbose: true)
```

### 🔤 Text and Bytes

📄 **IDL · Describe Files That Can Be Read**

```idl
interface Files {
    read(path: string): bytes;
}
```

🍎 **Swift · Read a File Into Data**

```swift
let data: Data = try files.read(path: "notes.txt")
```

Text crosses as UTF-8 and keeps every character, including embedded NUL. Each call copies the data.

### 🏷️ Enums

📄 **IDL · Describe Whether Someone Is Busy or Idle**

```idl
enum Availability { Idle = 0, Busy = 1 }
```

🍎 **Swift · Pick an Availability and Read Its Number**

```swift
let availability = Availability.busy
let raw = availability.rawValue
```

Cases are camelCase, so `Busy` becomes `.busy`. An unknown value from the other side fails the call instead of creating an invalid enum.

### 🚩 Flags

📄 **IDL · Describe Read and Write Sharing Rights**

```idl
flags Sharing { Read = 1, Write = 2 }
```

🍎 **Swift · Combine Sharing Rights and Check Write**

```swift
let sharing: Sharing = [.read, .write]
let canWrite = sharing.contains(.write)
```

Members are camelCase, like enum cases.

### 🔀 Variants

📄 **IDL · Describe a Reply That Finds a Person or Explains Why Not**

```idl
variant Reply {
    Found: Person;
    Missing: string;
    Nothing;
}
```

🍎 **Swift · Look Up a Person and Handle Each Reply**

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

### 📅 Dates, Timestamps and Durations

📄 **IDL · Describe an Event With a Day, a Moment and a Length**

```idl
record Event {
    day: date;
    at: timestamp;
    length: duration;
}
```

🍎 **Swift · Create an Event and Read Its Times**

```swift
let event = Event(day: try PolyGlueDate(year: 2024, month: 2, day: 29), at: try PolyGlueTimestamp(Date()), length: PolyGlueDuration(nanoseconds: 90_000_000_000))
let when: Date = event.at.date
let seconds = event.length.nanoseconds / 1_000_000_000
```

🍎 **Swift · Convert a Length to and from `Duration` on iOS 16, macOS 13 and Newer**

```swift
if #available(iOS 16, macOS 13, *) {
    let length = try PolyGlueDuration(.seconds(90))
    let duration: Duration = length.duration
}
```

Each type is a small exact wrapper. `PolyGlueDate` is a calendar day from year 1 to 9999 without time zone, so a date never moves to another day. `PolyGlueTimestamp` keeps UTC microseconds and `PolyGlueDuration` keeps nanoseconds. A conversion that would lose precision fails with `.precisionLoss`, and an invalid or out-of-range value fails with `.conversionFailed`.

### ❔ Optional Values

📄 **IDL · Describe a Catalog That May Find a Number**

```idl
interface Catalog {
    find(key: optional<string>): optional<int32>;
}
```

🍎 **Swift · Look Up a Missing and a Present Key**

```swift
let missing = try catalog.find(key: nil)
let found = try catalog.find(key: "apple")
```

### 📋 Arrays and Lists

📄 **IDL · Describe Stats That Sum Numbers and Find Names**

```idl
interface Stats {
    sum(values: array<int32>): int64;
    names(ids: list<uint64>): list<string>;
}
```

🍎 **Swift · Sum Numbers and Look Up Names**

```swift
let total = try stats.sum(values: [1, 2, 3])
let names = try stats.names(ids: [1, 2])
```

Use `array` for numbers you process in bulk and `list` for everything else.

Lists can also hold records, enums, flags, optionals, other lists and interfaces. This comes from [examples/apple/collections](../../examples/apple/collections).

📄 **IDL · Describe a Point on a Canvas**

```idl
record Point {
    x: int32;
    y: int32;
}

interface Viewer +cpp +swift {
    heard(shape: Shape): int32;
}

interface Canvas +cpp {
    static create(): Canvas;
    total(points: list<Point>): int64;
    availabilities(input: list<Availability>): list<Availability>;
    grid(rounds: list<list<int32>>, names: list<optional<string>>): list<list<Point>>;
    notify(viewers: list<Viewer>, shape: Shape): int32;
}
```

🍎 **Swift · Add Up Points and Reverse Availabilities**

```swift
let canvas = try Canvas.create()
let sum = try canvas.total(points: [Point(x: 1, y: 2), Point(x: 3, y: 4)])
let reversed = try canvas.availabilities(input: [.pending, .active])
let grid = try canvas.grid(rounds: [[1, 2], [3]], names: ["a", nil])
let heard = try canvas.notify(viewers: [SwiftViewer(), SwiftViewer()], shape: shape)
```

An enum element that the IDL does not declare, or a flags element with an unknown bit, fails the call. Swift reports `.invalidArgument` when it sends such an element and `.invalidDescriptor` when it receives one. When one element of a list cannot be converted, the whole call fails and nothing of the list is kept.

### 🗺️ Sets and Maps

A set becomes a Swift `Set` and a map a Swift dictionary. They work as arguments and results, inside records, lists and optionals, and as values of other maps.

📄 **IDL · Describe a Shelf With Labels and Counts**

```idl
record Shelf {
    labels: set<string>;
    counts: map<string, int64>;
    tags: map<int32, Tag>;
}

interface Pantry +cpp {
    static create(): Pantry;
    words(input: set<string>): set<string>;
    totals(input: map<string, int64>): map<string, int64>;
}
```

🍎 **Swift · Send Words and Totals to the Pantry**

```swift
let pantry = try Pantry.create()
let words = try pantry.words(input: ["a", "ç"])
let totals = try pantry.totals(input: ["one": 1])
```

Swift compares strings by their meaning, so `"\u{E9}"` and `"e\u{301}"` are equal `String` values. PolyGlue compares keys by their exact characters, like every other language, so a `string` element or key is a `PolyGlueTextKey`. You can write it as a string literal, and its `text` property gives the `String` back. Two keys that only look alike stay two keys.

🍎 **Swift · Keep Accented Words Apart as Keys**

```swift
let accents: [PolyGlueTextKey: Int32] = [PolyGlueTextKey("\u{E9}"): 1, PolyGlueTextKey("e\u{301}"): 2]
precondition(accents.count == 2)
```

A set or map with two equal keys fails the call with `.invalidArgument`, and nothing is merged.

### 🔁 Overloads

Operations with the same name are allowed when their argument labels or types differ, also when a derived interface overloads an operation it inherits. Swift calls the right one from the labels and types.

📄 **IDL · Describe a Pantry With Two Ways to Find**

```idl
interface Pantry +cpp {
    find(id: int32): string;
    find(name: string): int32;
}
```

🍎 **Swift · Find by Id and by Name**

```swift
let text = try pantry.find(id: 42)
let length = try pantry.find(name: "four")
```

The labels are the IDL parameter names, and two overloads always differ in their parameter types, so Swift can always tell them apart.

### 📌 Constants

Public constants become `let` values in camelCase. Their values are exact, including the int64 limits, the bits of every float and `-0.0`.

📄 **IDL · Describe a Size Limit, the Smallest Number and Primes**

```idl
const MaxItems: uint32 = 128;
const Smallest: int64 = -9223372036854775808;
const Primes: list<int32> = [2, 3, 5, 7];
const DefaultAvailability: Availability = Availability.Idle;
```

🍎 **Swift · Check the Generated Constants**

```swift
precondition(maxItems == 128 && smallest == Int64.min)
precondition(primes == [2, 3, 5, 7] && defaultAvailability == .idle)
```

A list constant is a Swift value, so changing a copy never changes the constant. A `bytes` constant is `Data`, and an `optional` constant is `nil` when the IDL sets it to `null`.

### 📞 Callbacks

A callback is a Swift closure. A scoped callback, the default, and a one-shot callback are plain closures: they can only be called during the call, and Swift does not let you keep them. A callback marked `@ownership("retained")` is `@escaping @Sendable`, so its receiver may keep it and call it later. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

📄 **IDL · Describe a Downloader That Reports Progress**

```idl
callback Progress(done: int64, total: int64): bool;

interface Downloader +cpp {
    static create(): Downloader;
    run(size: int64, progress: Progress): int64;
    keep(@ownership("retained") progress: Progress): void;
}
```

🍎 **Swift · Download While Checking the Progress**

```swift
let downloader = try Downloader.create()
let sent = try downloader.run(size: 5) { done, total in done < 3 }
try downloader.keep { done, _ in done == 7 }
```

A Swift implementation receives callbacks from C++ the same way. A scoped or one-shot closure that C++ keeps past its call fails with `.staleHandle`, a second call to a one-shot closure fails with `.invalidState`, and a status a closure throws reaches the caller.

#### 🧾 Interfaces in Callbacks

A callback takes and returns interface references. A Swift closure may keep a reference it receives after the call. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

📄 **IDL · Describe Callbacks That Pass Receipts**

```idl
callback Inspect(receipt: Receipt): bool;

callback Issue(total: int64): Receipt;

interface Downloader +cpp {
    audit(total: int64, inspect: Inspect): bool;
    settle(total: int64, issue: Issue): int64;
}
```

🍎 **Swift · Inspect and Issue Receipts**

```swift
var kept: Receipt?
let audited = try downloader.audit(total: 5) { receipt in
    kept = receipt
    return try receipt.total() == 5
}

if let kept {
    let settled = try downloader.settle(total: 9) { _ in kept }
}
```

🍎 **Swift · Read the Receipt a C++ Closure Returns**

```swift
func settle(total: Int64, issue: (Int64) throws -> Receipt) throws -> Int64 {
    try issue(total).total()
}
```

#### ↩️ Returned Callbacks

An operation can return a callback. The caller owns it, so it may keep the closure and call it later. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

📄 **IDL · Describe an Uploader That Returns a Label**

```idl
callback Label(value: string): string;

interface Uploader +swift {
    tagger(prefix: string): Label;
}
```

🍎 **Swift · Return a Label Closure**

```swift
func tagger(prefix: String) throws -> (String) throws -> String {
    { value in prefix + value }
}
```

🍎 **Swift · Call the Returned Pacer Later**

```swift
let pace = try downloader.pacer(step: 2)
let goesOn = try pace(1, 3)
```

#### ❔ Optional Callbacks

A synchronous operation can take an optional callback as an optional closure. Pass `nil` for no callback. A present closure has the lifetime of its parameter, and a retained one is `@Sendable`. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

📄 **IDL · Describe an Uploader That Takes an Optional Label**

```idl
interface Uploader +swift {
    relabel(text: string, label: optional<Label>): string;
}
```

🍎 **Swift · Name the Text With an Optional Closure**

```swift
func relabel(text: String, label: ((String) throws -> String)?) throws -> String {
    guard let label else {
        return text
    }

    return try label(text)
}
```

🍎 **Swift · Pass No Closure, Then One**

```swift
let quiet = try downloader.maybe(count: 3, progress: nil)
let counted = try downloader.maybe(count: 3) { done, _ in done != 2 }
```

#### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Progress(done: int64, total: int64): bool;
callback Label(value: string): string;
callback Survey(size: int64, progress: Progress): int64;
callback Brand(prefix: string): Label;

interface Uploader +swift {
    survey(size: int64, survey: Survey): int64;
    brand(brand: Brand): string;
}
```

🍎 **Swift · Hand the Survey a Progress Closure**

```swift
func survey(size: Int64, survey: (Int64, (Int64, Int64) throws -> Bool) throws -> Int64) throws -> Int64 {
    try survey(size) { done, _ in done % 2 == 1 }
}

func brand(brand: (String) throws -> (String) throws -> String) throws -> String {
    try brand("<")("x")
}
```

🍎 **Swift · Pass a Survey and a Brand**

```swift
let accepted = try downloader.survey(size: 4) { size, progress in
    var counted: Int64 = 0

    for done in 1...size where try progress(done, size) {
        counted += 1
    }

    return counted
}
let branded = try downloader.brand { prefix in { value in prefix + value } }
```

#### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe a Parcel That Holds Label Callbacks**

```idl
callback Label(value: string): string;

record Parcel {
    name: string;
    label: Label;
    spare: optional<Label>;
}

interface Uploader +swift {
    parcel(prefix: string): Parcel;
    wrap(parcel: Parcel): string;
    rewrap(text: string): string;
    labels(prefixes: list<string>): list<Label>;
    attempt(prefix: string): Result<Label, Refusal>;
}
```

🍎 **Swift · Return and Keep Label Closures Inside Values**

```swift
let lock = NSLock()
nonisolated(unsafe) var wrapped: Parcel?

func parcel(prefix: String) throws -> Parcel {
    Parcel(name: "swift", label: { value in prefix + value }, spare: { value in value + "?" })
}

func wrap(parcel: Parcel) throws -> String {
    lock.withLock { wrapped = parcel }
    return try parcel.label("w")
}

func labels(prefixes: [String]) throws -> [@Sendable (String) throws -> String] {
    prefixes.map { prefix in { value in prefix + value } }
}

func attempt(prefix: String) throws -> Result<@Sendable (String) throws -> String, Refusal> {
    prefix.isEmpty ? .failure(.closed) : .success({ value in prefix + value })
}
```

🍎 **Swift · Pass a Parcel and Call the Callbacks a Value Holds**

```swift
let wrapped = try downloader.wrap(parcel: Parcel(name: "swift", label: { value in value + "!" }))
let parcel = try downloader.parcel(prefix: "#")
let named = try parcel.label("x")
let labels = try downloader.labels(prefixes: ["a", "b"])
let attempted = try downloader.attempt(prefix: "t")
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Tag and a Board of Labels**

```idl
variant Tag {
    Plain: string;
    Named: Label;
}

interface Uploader +swift {
    tagOf(prefix: string): Tag;
    boards(prefixes: list<string>): map<string, Label>;
}
```

🍎 **Swift · Return Labels in a Variant and a Map**

```swift
func tagOf(prefix: String) throws -> Tag {
    .named({ value in prefix + value })
}

func boards(prefixes: [String]) throws -> [PolyGlueTextKey: @Sendable (String) throws -> String] {
    Dictionary(uniqueKeysWithValues: prefixes.map { prefix in (PolyGlueTextKey(prefix), { @Sendable value in prefix + value }) })
}
```

🍎 **Swift · Call the Labels a Variant and a Map Hold**

```swift
if case .named(let tagOf) = try downloader.tagOf(prefix: "#") {
    print(try tagOf("x"))
}
let boards = try downloader.boards(prefixes: ["m", "n"])
let boarded = try boards["m"]?("x")
```

#### 🔁 Callbacks in Async Operations

An async operation takes callbacks too, as `@escaping @Sendable` closures, because the operation runs after the call that starts it returns. The operation keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread meanwhile, and a call after that fails with `.staleHandle`. A one-shot callback works once until the operation completes. An async operation also takes optional callbacks and completes with a callback that the caller owns.

📄 **IDL · Describe a Count That Reports Progress Later**

```idl
interface Counter +cpp {
    static create(): Counter;
    async count(steps: int64, progress: Progress): int64;
}

interface Uploader +swift {
    async push(steps: int64, progress: Progress): int64;
}
```

🍎 **Swift · Count While Checking the Progress**

```swift
let counted = try await Counter.create().count(steps: 4) { done, _ in done < 3 }
```

🍎 **Swift · Report Progress From a Task**

```swift
func push(steps: Int64, progress: @escaping @Sendable (Int64, Int64) throws -> Bool) async throws -> Int64 {
    var done: Int64 = 0

    while try done < steps && progress(done + 1, steps) {
        await Task.yield()
        done += 1
    }

    return done
}
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface Counter +cpp {
    async pacing(step: int64): Progress;
}
```

🍎 **Swift · Keep the Progress Closure**

```swift
let pacing = try await counter.pacing(step: 2)
let paced = try pacing(1, 3) && !pacing(2, 3)
```

🍎 **Swift · Complete With a Progress Closure**

```swift
func pacing(step: Int64) async throws -> @Sendable (Int64, Int64) throws -> Bool {
    await Task.yield()
    return { done, total in done + step <= total }
}
```

### ⏳ Async Operations

📄 **IDL · Describe a Photo Loader That Loads Later**

```idl
interface PhotoLoader {
    async load(id: int32): string;
}
```

🍎 **Swift · Load a Photo With Await**

```swift
let photo = try await photos.load(id: 7)
```

An async protocol is `Sendable`. To implement it, write an `async throws` method:

🍎 **Swift · Implement the Photo Loader**

```swift
final class DiskPhotoLoader: PhotoLoader {
    func load(id: Int32) async throws -> String {
        "photo-\(id).jpg"
    }
}
```

Cancelling the Swift task asks the other side to stop and throws `CancellationError` when cancellation wins. It works in the other direction too: PolyGlue runs your implementation in a task and cancels that task when the caller cancels, so `Task.isCancelled` and `Task.sleep` see it. An error you throw reaches the caller with its message.

A `static async` operation of a C++ interface is an `async throws` static method, so you call it without an instance.

📄 **IDL · Describe a Planner That Reminds Later**

```idl
interface Planner +cpp {
    static async remind(note: string, minutes: int32): string;
}
```

🍎 **Swift · Set a Reminder With Await**

```swift
let reminder = try await Planner.remind(note: "standup", minutes: 5)
```

A static operation can return an interface with async operations that Swift only calls. `create()` returns a new C++ object, and `shared()` returns the one object the C++ code keeps. The [C++ guide](cpp.md#-static-factories) shows both factories.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🍎 **Swift · Fetch a Page With the Shared Client**

```swift
let client = try HttpClient.shared()
let response = try await client.fetch(url: "https://example.com")
```

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them. This code is based on [examples/apple/timeline](../../examples/apple/timeline).

📄 **IDL · Describe a Planner and an Attendee That Pass Guests**

```idl
record Pass {
    guest: Guest;
    seat: int32;
}

interface Planner +cpp {
    async seat(group: list<Guest>, pass: Pass): Entry;
}

interface Attendee +cpp +swift {
    async greet(group: list<Guest>): optional<Guest>;
}
```

🍎 **Swift · Seat a Group With Await**

```swift
let ivo = try timeline.invite(name: "Ivo")
let eva = try timeline.invite(name: "Eva")
let entry = try await planner.seat(group: [ivo, eva], pass: Pass(guest: eva, seat: 4))
```

🍎 **Swift · Greet a Group Later**

```swift
final class SwiftAttendee: Attendee, Sendable {
    func greet(group: [Guest]) async throws -> Guest? {
        group.last
    }
}
```

### 🧾 Results

📄 **IDL · Describe a Sign-In That Can Fail**

```idl
enum LoginError { InvalidCredentials = 1 }

interface SignIn {
    login(user: string, password: string): Result<string, LoginError>;
}
```

🍎 **Swift · Sign In and Handle Each Answer**

```swift
switch try signIn.login(user: "ana", password: "secret") {
case .success(let name):
    print(name)
case .failure(.invalidCredentials):
    print("wrong password")
}
```

`try` handles runtime failures. The `Result` carries business errors.

A result can also be a parameter, a record field, a list element, an optional payload or part of an async operation's values. A result whose failure is an enum is a `Swift.Result`. Any other result is a `PolyGlueResult`, and a `Result<void, E>` with such a failure is a `PolyGlueVoidResult` whose success has no payload.

📄 **IDL · Describe a Verdict That Holds Results**

```idl
record Verdict {
    points: Result<int32, Mood>;
    note: Result<string, Person>;
    history: list<Result<int32, Mood>>;
    pending: optional<Result<void, Person>>;
}

interface Timeline +cpp {
    review(verdict: Verdict): Verdict;
    settle(done: Result<void, Person>): string;
}
```

🍎 **Swift · Review a Verdict and Settle It**

```swift
let verdict = Verdict(points: .success(4), note: .failure(Person(name: "Ana", age: 3)), history: [.success(1), .failure(.busy)], pending: nil)
let reviewed = try timeline.review(verdict: verdict)

if case .success(let points) = reviewed.points {
    print(points)
}

let settled = try timeline.settle(done: .success)
```

These snippets come from [examples/apple/timeline](../../examples/apple/timeline), where C++ reviews the verdict and a Swift attendee receives one from C++.

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueWeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or `nil` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value or a `Result` value of a synchronous operation. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

📄 **IDL · Remember a Receipt Weakly**

```idl
record Watch {
    name: string;
    target: WeakRef<Receipt>;
    backup: optional<WeakRef<Receipt>>;
}

interface Downloader +cpp {
    static create(): Downloader;
    issue(total: int64): Receipt;
    remember(receipt: WeakRef<Receipt>): void;
    recall(): int64;
}

interface Uploader +swift {
    weigh(receipt: WeakRef<Receipt>): int64;
}
```

🟦 **C++ · Lock the Remembered Receipt**

```cpp
void CppDownloader::remember(polyglue::WeakRef<demo::Receipt> receipt) {
    storedReceipt = std::move(receipt);
}

int64_t CppDownloader::recall() {
    const auto receipt = storedReceipt.lock();
    return receipt ? receipt->total() : -1;
}
```

🍎 **Swift · Hand C++ a Weak Receipt**

```swift
let receipt = try downloader.issue(total: 7)
let weak = try PolyGlueWeakRef(receipt)
try downloader.remember(receipt: weak)
let total = try downloader.recall()
```

🍎 **Swift · Lock a Weak Receipt in an Implementation**

```swift
func weigh(receipt: PolyGlueWeakRef<Receipt>) throws -> Int64 {
    try receipt.lock()?.total() ?? -1
}
```

You can weaken a reference that another language implements, such as the receipt C++ returned. A weak reference can also name an interface of a module you import, because the module that declares an interface generates its weak functions.

Lists, dictionaries and results hold weak references too, and each one stays weak.

📄 **IDL · Line Up Receipts Weakly**

```idl
interface Uploader +swift {
    line(receipts: list<WeakRef<Receipt>>): list<WeakRef<Receipt>>;
    first(receipts: list<WeakRef<Receipt>>): Result<WeakRef<Receipt>, string>;
}

interface Downloader +cpp {
    occupant(named: map<string, WeakRef<Receipt>>, name: string): Result<WeakRef<Receipt>, string>;
}
```

🍎 **Swift · Find the Receipt of a Name**

```swift
let occupant = try downloader.occupant(named: ["attic": weak], name: "attic")

if case .success(let found) = occupant {
    let total = try found.lock()?.total()
}
```

🍎 **Swift · Receive and Return Lists and Results of Weak Receipts**

```swift
func line(receipts: [PolyGlueWeakRef<Receipt>]) throws -> [PolyGlueWeakRef<Receipt>] {
    receipts.reversed()
}

func first(receipts: [PolyGlueWeakRef<Receipt>]) throws -> PolyGlueResult<PolyGlueWeakRef<Receipt>, String> {
    receipts.first.map { .success($0) } ?? .failure("nobody")
}
```

A record field holds lists, maps and results of weak references the same way.

📄 **IDL · Group Receipts Weakly in a Record**

```idl
record Crowd {
    members: list<WeakRef<Receipt>>;
    rooms: map<string, WeakRef<Receipt>>;
    lead: Result<WeakRef<Receipt>, string>;
}
```

🍎 **Swift · Regroup a Crowd**

```swift
let spare = try downloader.issue(total: 9)
let backup = try PolyGlueWeakRef(spare)
let crowd = Crowd(members: [weak, backup], rooms: ["attic": weak], lead: .success(backup))
let regrouped = try downloader.regroup(crowd: crowd)
let total = try regrouped.members.first?.lock()?.total()
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Receipts**

```idl
interface Counter +cpp {
    async noticeLater(receipt: WeakRef<Receipt>): WeakRef<Receipt>;
    async regroupLater(lead: WeakRef<Receipt>, crowd: Crowd): Crowd;
}

interface Uploader +swift {
    async regroupLater(lead: WeakRef<Receipt>, crowd: Crowd): Crowd;
}
```

🍎 **Swift · Regroup a Crowd Later**

```swift
func regroupLater(lead: PolyGlueWeakRef<Receipt>, crowd: Crowd) async throws -> Crowd {
    await Task.yield()
    return Crowd(members: crowd.members.reversed(), rooms: crowd.rooms, lead: .success(lead))
}
```

🍎 **Swift · Await Weak Receipts**

```swift
let counter = try Counter.create()
let noticed = try await counter.noticeLater(receipt: weak)
let regrouped = try await counter.regroupLater(lead: weak, crowd: crowd)
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Receipts**

```idl
interface Counter +cpp {
    members(crowd: Crowd): Stream<WeakRef<Receipt>>;
}

interface Uploader +swift {
    members(crowd: Crowd): Stream<WeakRef<Receipt>>;
}
```

🍎 **Swift · Stream the Members**

```swift
func members(crowd: Crowd) throws -> PolyGlueStream<PolyGlueWeakRef<Receipt>> {
    PolyGlueStream(AsyncStream { continuation in
        for member in crowd.members {
            continuation.yield(member)
        }

        continuation.finish()
    })
}
```

🍎 **Swift · Read Weak Receipts**

```swift
var members: [PolyGlueWeakRef<Receipt>] = []

for try await member in try counter.members(crowd: crowd) {
    members.append(member)
}
```

### 🧬 Inheritance

A derived interface Swift implements is a protocol that refines its base protocol. A derived interface implemented only in C++ is a class: it subclasses its base class, or conforms to its base protocol. This code comes from [examples/apple/inheritance](../../examples/apple/inheritance).

📄 **IDL · Describe a Dog That Is an Animal and a Resident**

```idl
interface Resident { name(): string; }
interface Animal : Resident { legs(): int32; }
interface Dog : Animal +cpp { bark(times: int32): string; }
```

🍎 **Swift · Check Whether the Favorite Resident Is a Dog**

```swift
let favorite = try keeper.favorite()
if let dog = favorite as? Dog {
    print(try dog.bark(times: 2))
}
```

A reference arrives as the most derived interface its implementation advertises, so `as?` casts it down. A Swift implementation passed as a base interface is bound as the most derived protocol it conforms to. A protocol Swift implements cannot refine an interface only C++ implements.

The base can also come from a module you import, such as a repository `Stopwatch` that inherits the domain `Clock`. The domain module cannot know the stopwatch, so a clock it returns, such as the one in its service slot, does not cast with `as?`. `ServiceRegistry.cast(_:to:)` asks the implementation instead, as `cast` does in C++. This code comes from [examples/apple/modules](../../examples/apple/modules).

🍎 **Swift · Read the Stopwatch Stored as the Domain Clock**

```swift
try ServiceRegistry.set(Clock.self, SwiftStopwatch())
let stopwatch = try ServiceRegistry.cast(ServiceRegistry.get(Clock.self), to: Stopwatch.self)
print(try stopwatch?.elapsed() ?? -1)
```

A class Swift only calls is `open`, so a module that imports it can derive from it. Its initializer is not public, so only generated code makes one.

#### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous.

📄 **IDL · Describe a Night Feeder That Is Also a Feeder**

```idl
interface Feeder +cpp +swift {
    async feed(grams: int32): int32;
}

interface NightFeeder : Feeder +cpp +swift {
    async lamp(): string;
    shift(): int32;
}
```

🍎 **Swift · Implement a Night Feeder**

```swift
final class SwiftNightFeeder: NightFeeder {
    func feed(grams: Int32) async throws -> Int32 {
        grams * 3
    }

    func lamp() async throws -> String {
        "lit"
    }

    func shift() throws -> Int32 {
        2
    }
}
```

🍎 **Swift · Store a Night Feeder as the Feeder and Cast It Back**

```swift
try ServiceRegistry.set((any Feeder).self, SwiftNightFeeder())
let feeder = try ServiceRegistry.get((any Feeder).self)
let grams = try await feeder.feed(grams: 4)
let lamp = try await ServiceRegistry.cast(feeder, to: (any NightFeeder).self)?.lamp()
```

The service reference reaches whatever the slot holds, so `ServiceRegistry.cast(_:to:)` asks the stored implementation. C++ casts a Swift night feeder passed as a feeder down to a night feeder. [InheritanceCheck.swift](../../examples/apple/inheritance/swift/InheritanceCheck.swift) also checks a C++ night feeder and an `Aviary` that inherits the synchronous `Resident`.

### 🧪 Generic Records

Each concrete generic record is its own struct named after its types, such as `PageTag` for `Page<Tag>` and `PagePageInt32` for `Page<Page<int32>>`. A `specialize` declaration adds a `typealias`, such as `public typealias TagPage = PageTag`. This code comes from [examples/apple/generics](../../examples/apple/generics).

🍎 **Swift · Get a Page of Tags**

```swift
let tags: TagPage = try catalog.tags(page: 4)
print(tags.items.map(\.label))
```

### 🛑 Cancellation

A `CancellationToken` parameter is a `PolyGlueCancellationToken`. It only observes cancellation: read `isCancellationRequested`. A `PolyGlueCancellationSource` owns the right to cancel its token, and releasing a source does not cancel it. A call with a token that is already cancelled fails with `.cancelled` before the implementation runs. This code comes from [examples/apple/cancellation](../../examples/apple/cancellation).

🍎 **Swift · Cancel a Probe With a Cancellation Source**

```swift
let source = try PolyGlueCancellationSource()
let size = try downloads.probe(size: 5, cancellation: source.token)
source.cancel()
```

An async method is cancelled with its task, whether you call it or implement it, so it needs no token for that. `PolyGlueCancellationSource.withTaskCancellation { token in ... }` gives a token that the current task's cancellation cancels, for methods that declare one.

### 🌊 Streams

A `Stream<T>` result is a `PolyGlueStream<T>`, an `AsyncSequence` you read once with `for try await`. Swift asks for one item at a time, so the producer never runs ahead. Leaving the loop early or cancelling the reading task cancels the stream, and a stream that fails throws a `PolyGlueRuntimeError` with its status, whose `description` is the message the producer gave. This code comes from [examples/apple/streams](../../examples/apple/streams).

🍎 **Swift · Read Each Reading From a Stream**

```swift
for try await reading in try sensor.readings(count: 5) {
    print(reading.label)
}
```

A Swift implementation returns any `AsyncSequence` wrapped in `PolyGlueStream`. PolyGlue reads it in a task and waits for the reader's demand. When the reader leaves, PolyGlue cancels that task, so a sequence that waits for its next item stops. A sequence that throws ends the stream with its status and passes its message to the reader. An `async` operation that returns a stream is an `async` method that returns the `PolyGlueStream`.

🍎 **Swift · Send Numbers as a Stream**

```swift
func numbers(count: Int32) throws -> PolyGlueStream<Int64> {
    PolyGlueStream(AsyncStream { continuation in
        for value in 1...Int64(count) { continuation.yield(value) }
        continuation.finish()
    })
}
```

A stream can also carry references to interfaces and `PolyGlueData` buffers in both directions. Each item holds its own reference, so you keep an item as long as you need it. Keep the object that produces a stream alive while the stream is read.

🍎 **Swift · Read Probes and Frames From C++**

```swift
for try await probe in try sensor.probes(count: 3) {
    print(try probe.name())
}

for try await frame in try sensor.frames(count: 3) {
    print(try frame.bytes())
}
```

An item can also hold interfaces and `PolyGlueData` buffers inside a record, an optional, a list, a map, a `Result` or a variant, in both directions.

📄 **IDL · Stream Shots in Both Directions**

```idl
record Shot {
    label: string;
    photo: DataRef;
}

interface Feed +swift {
    shots(): Stream<Shot>;
}

interface Sensor +cpp {
    shots(count: int32): Stream<Shot>;
}
```

🍎 **Swift · Stream New Shots to C++**

```swift
func shots() throws -> PolyGlueStream<Shot> {
    let photo = try PolyGlueData.copy(Foundation.Data([1, 2]))

    return PolyGlueStream(AsyncStream { continuation in
        continuation.yield(Shot(label: "shot 0", photo: photo))
        continuation.finish()
    })
}
```

🍎 **Swift · Read the Shots C++ Streams**

```swift
for try await shot in try sensor.shots(count: 2) {
    print(shot.label, try shot.photo.bytes())
}
```

### ✏️ Custom Names

`@c.name` changes the shared C symbol and has no visible effect in Swift. `@swift.name` renames a Swift declaration, and on a method it can set the argument labels too, such as `@swift.name("index(of:in:)")`. `@swift.label("to")` sets the label of one parameter, and `_` removes it. A name with the wrong number of labels fails with `SWIFT_NAME`.

### 🍏 Apple Availability

`@platform.apple` sets the minimum Apple system versions of a type or an operation:

📄 **IDL · Describe a Camera Available on Newer Systems**

```idl
interface Camera +swift {
    @platform.apple(ios: "99.0", macos: "99.0")
    capture(frame: Frame): Frame;

    size(): int32;
}
```

The generated Swift carries `@available(iOS 99.0, macOS 99.0, visionOS 1.0, *)`. The platforms you omit are not restricted, except that Mac Catalyst follows iOS. A declaration is never more widely available than what it uses: a record needs the types of its fields, an interface needs its base, and an operation needs its interface and the types of its arguments and result. A platform it omits takes the needed version, and a lower version fails. When another language calls a Swift implementation of an operation that needs a newer system than the one running, the call fails with `.unavailablePlatform` before your Swift code runs. [examples/apple/availability](../../examples/apple/availability) proves this with a C++ caller.

## 🧱 Buffers

Swift passes its own `Data` to a `DataView` parameter without copying it. Native code reads the bytes in place for the call. A `MutableDataView` parameter is `inout Data`, and native code writes into it in place. A `DataRef` is a `PolyGlueData`, which owns shared native bytes. Passing it or keeping it never copies the bytes.

🍎 **Swift · Process Pixels in Place**

```swift
let processor = try ImageProcessor.create()
var pixels = Data(count: 12)
try processor.processInPlace(layout: layout, data: &pixels)
let gray = try processor.process(layout: layout, data: pixels)
let copy = try gray.bytes()
```

`PolyGlueData.copy(_:)` makes a snapshot of your `Data`, and `bytes()` copies the native bytes back into new `Data`. `withUnsafeBytes` and `withUnsafeMutableBytes` read or write in place while a lease pins the bytes, so the pointer is only valid inside the closure. `PolyGlueData.copyCount()` reports the copies the runtime made, which [examples/camera](../../examples/camera) and [examples/http](../../examples/http) check exactly.

A Swift implementation receives buffers too. A `DataView` arrives as its own `Data`, so nothing you keep can outlive the caller's bytes. A `MutableDataView` arrives as `inout Data`, and the bytes you leave in it go back to the caller when your function returns. Keep its size, because a different size fails the call. A `DataRef` arrives as your own `PolyGlueData`, so you can keep it, and a `PolyGlueData` you return goes to C++ without a copy. A closure passed as a callback receives buffers the same way. A `DataRef` inside a record, an optional, a list, a map value or a `Result` follows the same rules in both directions, so the implementation may keep the one it receives.

📄 **IDL · Describe a Retoucher Written in Swift**

```idl
interface Retoucher +swift {
    measure(photo: DataView): uint32;
    brighten(photo: MutableDataView): void;
    pin(photo: DataRef): void;
    print(size: int32): DataRef;
}
```

🍎 **Swift · Retouch the Photo C++ Lends**

```swift
final class SwiftRetoucher: Retoucher, @unchecked Sendable {
    private let lock = NSLock()
    private var pinned: PolyGlueData?

    func measure(photo: Foundation.Data) throws -> Swift.UInt32 {
        photo.reduce(0) { $0 + Swift.UInt32($1) }
    }

    func brighten(photo: inout Foundation.Data) throws {
        photo = Foundation.Data(photo.map { $0 + 10 })
    }

    func pin(photo: PolyGlueData) throws {
        lock.withLock { pinned = photo }
    }

    func print(size: Swift.Int32) throws -> PolyGlueData {
        try PolyGlueData.copy(Foundation.Data((0..<Swift.UInt8(size)).map { 7 + $0 }))
    }
}
```

The lock protects `pinned`, so the class is safe to share. [SwiftRetoucher.swift](../../examples/apple/timeline/swift/SwiftRetoucher.swift) is a larger version with a `Mutex`.

An async operation takes and returns a `DataRef` too, in both directions. The operation keeps its own reference until it completes, so an `async` implementation can read it after it suspends.

📄 **IDL · Develop a Photo Asynchronously**

```idl
interface Retoucher +swift {
    async develop(photo: DataRef): DataRef;
}
```

🍎 **Swift · Develop the Photo C++ Passes**

```swift
func develop(photo: PolyGlueData) async throws -> PolyGlueData {
    try PolyGlueData.copy(Foundation.Data(try photo.bytes().map { $0 + 1 }))
}
```

🍎 **Swift · Develop a Photo in C++**

```swift
let photo = try await planner.develop(photo: try PolyGlueData.copy(Foundation.Data([1, 2, 3])))
```

A `DataRef` also crosses inside the records, lists and optionals of an async operation. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Proofs Asynchronously**

```idl
interface Retoucher +swift {
    async mount(proofs: list<Proof>): optional<Proof>;
}

interface Planner +cpp {
    async album(proof: Proof): list<Proof>;
}
```

🍎 **Swift · Mount the Proofs C++ Passes**

```swift
func mount(proofs: [Proof]) async throws -> Proof? {
    proofs.last.map { Proof(photo: $0.photo, caption: $0.caption + " mounted") }
}
```

🍎 **Swift · Build an Album in C++**

```swift
let album = try await planner.album(proof: Proof(photo: try PolyGlueData.copy(Foundation.Data([4, 5, 6])), caption: "noon"))
```

🍎 **Swift · Tint a Photo in a Closure**

```swift
let tinted = try timeline.tint { photo, shade in
    let offset = try shade.bytes()[0]
    photo = Foundation.Data(photo.map { $0 + offset })
    return try PolyGlueData.copy(Foundation.Data([4, 2]))
}
```

## 🚀 Next Steps

- [Getting started](../getting-started.md)
- [Call code across languages](../cross-layer-calls.md)
- [IDL feature guide](../idl-feature-guide.md)
- Runnable examples: [examples/apple/registry](../../examples/apple/registry), [examples/apple/async](../../examples/apple/async) and the other folders in [examples/apple](../../examples/apple).
