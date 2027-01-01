# 🍎 PolyGlue for Swift

PolyGlue generates Swift protocols, structs and enums for your IDL, with one file for each type. A Swift app on iOS or macOS can call services written in C++ and can provide services that C++ calls. This page shows how to build the generated code, call and implement interfaces, use service slots and use each IDL feature in Swift.

## 🛠️ Generate and Build

Declare the `swift` target for the app and the `cpp` target for your C++ core.

📄 **YAML · Name the Swift Module**

```yaml
module:
  name: demo
targets:
  cpp: {}
  swift:
    module: Demo
```

Copy the PolyGlue support once, then generate the code.

💻 **Shell · Write the Support and the Code**

```bash
polyglue support --config module.yaml
polyglue generate --config module.yaml
```

📁 **Files · The Generated Code and the Support**

```text
generated/
  swift/                     The Swift module Demo, with one file for each type
    Store.swift
    Settings.swift
  c/                         The C API of the module, as the Clang module DemoC
  cpp/                       The C++ headers your core includes
  bridge/                    The C++ code behind both
  support/                   The PolyGlue support, one copy for the app
    swift/                   The Swift module PolyGlue, with ServiceRegistry and the rest
    core/                    The PolyGlue runtime, in C++
    c/include/  cpp/include/
    cmake/                   Functions for a build with CMake
```

The Swift module name is `targets.swift.module`, by default the module name in PascalCase. Your package and every `import` use it, and the C module has the same name with `C` at the end. When another module imports this one, the name must differ from the names of its types, because Swift would read `Shop.Order` as a member of a type `Shop`. PolyGlue reports that as `SWIFT_NAME_COLLISION`.

### 🛠️ Swift Package

Your own `Package.swift` compiles the generated code. SwiftPM refuses a target outside the package folder, so put the file above `generated`. This package builds an app with its C++ core from source:

🍎 **Swift · Describe the Swift Package**

```swift
// swift-tools-version: 6.0
import PackageDescription

let support = "generated/support"

let package = Package(
    name: "App",
    platforms: [.macOS(.v12)],
    targets: [
        // The support, which every module shares.
        .target(name: "PolyGlueRuntime", path: support, sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(support)/swift"),

        // The generated module: its C API and its Swift code.
        .target(name: "DemoC", dependencies: ["PolyGlueRuntime"], path: "generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "Demo", dependencies: ["DemoC", "PolyGlue"], path: "generated/swift"),

        // Your C++ core and your app.
        .target(name: "DemoCore", dependencies: ["PolyGlueRuntime"], path: ".", sources: ["cpp", "generated/bridge/common", "generated/c/internal"], publicHeadersPath: "generated/cpp", cxxSettings: [.headerSearchPath("generated"), .headerSearchPath("generated/c"), .headerSearchPath("\(support)/cpp/include")]),
        .executableTarget(name: "App", dependencies: ["Demo", "DemoCore", "PolyGlue"], path: "app"),
    ],
    cxxLanguageStandard: .cxx20
)
```

🍎 **Swift · Import the Generated Module**

```swift
import Demo
import PolyGlue
```

- **The names.** The Swift target has the name of `targets.swift.module`, and the C target the same name with `C` at the end.
- **The imports.** `Demo` has the types of your IDL. Add `import PolyGlue` where you use `ServiceRegistry`, `PolyGlueRuntimeError` or another type that every module shares.
- **C++20.** The support and the C++ code need it, and `cxxLanguageStandard` sets it.
- **The oldest systems.** The code runs on macOS 12, iOS 15, tvOS 15, watchOS 8, visionOS 1 and Mac Catalyst 15 or later.

[examples/greetings/Package.swift](../../examples/greetings/Package.swift) is a complete package of this kind. [Swift Package and Xcode](../build-integration.md#-swift-package-and-xcode) shows an SDK with two modules.

### 📦 Put the C++ Core in an XCFramework

An SDK often ships its C++ core compiled. An XCFramework holds one library per platform, such as iOS devices and simulators, and SwiftPM links the right one. Build the core as a static library with CMake:

🔨 **CMake · Build the C++ Core**

```cmake
cmake_minimum_required(VERSION 3.25)
project(demo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(generated/support/cmake/polyglue.cmake)

add_library(demo-core STATIC cpp/demo-core.cpp)
polyglue_add_module(demo-core generated LANGUAGES cpp swift)
```

💻 **Shell · Create the XCFramework**

```bash
cmake -S . -B build/core -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build build/core
xcodebuild -create-xcframework -library build/core/libdemo-core.a -output Demo.xcframework
```

The package names the XCFramework in place of the C++ sources:

🍎 **Swift · Describe the Swift Package With a Binary Target**

```swift
// swift-tools-version: 6.0
import PackageDescription

let support = "generated/support"

let package = Package(
    name: "App",
    platforms: [.macOS(.v12)],
    targets: [
        .target(name: "PolyGlueRuntime", path: support, sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(support)/swift"),
        .target(name: "DemoC", dependencies: ["PolyGlueRuntime"], path: "generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "Demo", dependencies: ["DemoC", "PolyGlue"], path: "generated/swift"),
        .binaryTarget(name: "DemoCore", path: "Demo.xcframework"),
        .executableTarget(name: "App", dependencies: ["Demo", "DemoCore", "PolyGlue"], path: "app", linkerSettings: [.linkedLibrary("c++")]),
    ],
    cxxLanguageStandard: .cxx20
)
```

- **The runtime is not in the XCFramework.** The package compiles it in `PolyGlueRuntime`, and CMake keeps it in a library of its own, `polyglue-runtime`. Do not add that library to the XCFramework, or the app has the runtime twice.
- **The name of the binary target.** It must differ from the name of the Swift module, such as `DemoCore` beside `Demo`. The file can still be `Demo.xcframework`.

[examples/apple/modules/Package.swift](../../examples/apple/modules/Package.swift) is an SDK with a compiled core.

### 🛠️ Without SwiftPM

With `swiftc`, compile the Swift support module once and the generated Swift into its own module. Both use the same `-package-name`, so the generated code reaches the helpers of the support while your code sees only the public API. Link the C++ core and the runtime library `polyglue-runtime`, which CMake builds.

💻 **Shell · Build the Modules Without SwiftPM**

```bash
mkdir -p modules
support=generated/support
common="-swift-version 6 -package-name PolyGlue -parse-as-library -I modules -I generated/c -I $support/c/include"
swiftc $common -module-name PolyGlue -emit-module -emit-module-path modules/PolyGlue.swiftmodule \
    -emit-library -static $support/swift/*.swift $support/swift/internal/*.swift -o modules/libPolyGlue.a
swiftc $common -module-name Demo -emit-module -emit-module-path modules/Demo.swiftmodule \
    -emit-library -static generated/swift/*.swift -o modules/libDemo.a
```

A module with [external types](../external-types.md), or with an interface that extends one of another module, also has the folder `generated/swift/internal`. Add its files to the last command.

[examples/apple/swift-module.sh](../../examples/apple/swift-module.sh) runs these two steps. It takes the generated folder, the support folder, the folder of the compiled modules and more arguments for `swiftc`. The full working builds are in [.github/workflows/swift.yml](../../.github/workflows/swift.yml).

### 📥 Several Modules

List the modules in one project file, and one support folder serves all of them. This comes from [examples/apple/modules](../../examples/apple/modules).

📄 **YAML · List the Modules of the App**

```yaml
project:
  name: accounts
modules:
  - domain/module.yaml
  - repository/module.yaml
```

Put `Package.swift` above the modules and add two targets for each one, as [Swift Package and Xcode](../build-integration.md#-swift-package-and-xcode) shows. A module that imports another one depends on that module in each target, the Swift target on its Swift target and the C target on its C target. Names such as `PolyGlueData` mean the same type in all of them. Give two modules with the same name different values in `targets.swift.module`.

A module that converts external types with a Swift adapter compiles the adapter in its own target, as [External Types](../external-types.md#-build-a-swift-module-with-adapters) shows.

Without SwiftPM, compile the imported module first. Then compile the importing one with the `c` folder of the imported module on the import path:

💻 **Shell · Build Two Modules in Order**

```bash
sh examples/apple/swift-module.sh domain/generated generated/support modules
sh examples/apple/swift-module.sh repository/generated generated/support modules -I domain/generated/c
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

An interface marked `+cpp` is implemented in C++. Swift sees a class: it can call it but not implement it. A `static` factory is a static method on that class, so you create the object on the type itself, with no registration. Swift releases the object when the last reference goes away.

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

`close` detaches Swift from the app binary. It clears the services Swift set and waits until native code has released every Swift object. The number is the longest wait in milliseconds. Every reference Swift still holds then fails with `.closedAttachment`, and the next use attaches Swift again. Most apps never call it, because the process ends. [Detach a Language](../threading.md#-detach-a-language) explains when to use it.

🍎 **Swift · Detach Swift**

```swift
try ServiceRegistry.close(timeoutMilliseconds: 5_000)
```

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

The class needs an `init()` without arguments, conforms to the interface and is `Sendable`. The generated module cannot name a class of your app, so `generate` also writes two files to `generated/swift/implementations`:

- **`services-implementations.swift`** creates each named class. Compile it in your app target, so the compiler checks that the class exists and conforms. If you forget the file, the app does not link, and the linker names the missing creator, such as `services_device_name_create_swift`.
- **`services-implementations.c`** declares the named classes while the app loads. Compile it in a C target of its own, which your app depends on.

🍎 **Swift · Describe the Package With the Implementations**

```swift
// swift-tools-version: 6.0
import PackageDescription

let support = "generated/support"

let package = Package(
    name: "App",
    platforms: [.macOS(.v12)],
    targets: [
        .target(name: "PolyGlueRuntime", path: support, sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(support)/swift"),
        .target(name: "ServicesC", dependencies: ["PolyGlueRuntime"], path: "generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "Services", dependencies: ["PolyGlue", "ServicesC"], path: "generated/swift", exclude: ["implementations"]),

        // Declares the named classes while the app loads.
        .target(name: "ServicesImplementations", dependencies: ["PolyGlueRuntime"], path: "generated/swift/implementations", exclude: ["services-implementations.swift"], publicHeadersPath: "."),

        // Your C++ core, and your app with the file that creates its classes.
        .target(name: "ServicesCore", dependencies: ["PolyGlueRuntime"], path: ".", sources: ["cpp", "generated/bridge/common", "generated/c/internal"], publicHeadersPath: "generated/cpp", cxxSettings: [.headerSearchPath("generated"), .headerSearchPath("generated/c"), .headerSearchPath("\(support)/cpp/include")]),
        .executableTarget(name: "App", dependencies: ["PolyGlue", "Services", "ServicesCore", "ServicesImplementations"], path: ".", sources: ["app", "generated/swift/implementations/services-implementations.swift"]),
    ],
    cxxLanguageStandard: .cxx20
)
```

Without SwiftPM, compile the C file and link its object file directly, not from a static library, because the linker drops unused objects from libraries. [examples/apple/swift-module.sh](../../examples/apple/swift-module.sh) writes it to `<Module>-implementations.o`. [Create an implementation on first use](../cross-layer-calls.md#-create-an-implementation-on-first-use) has the rules.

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

[Call code across languages](../cross-layer-calls.md#-service-slots) shows services in every language, and [examples/player](../../examples/player) implements a media player with `AVAudioPlayer` and a `Mutex` that C++ controls.

## 🚨 Errors

Every generated operation `throws`, unless the IDL marks it with [`@swift.nothrow`](#-calls-without-try). A failure in the other language arrives as `PolyGlueRuntimeError`, and its `status` tells you what happened. Its `details` hold the failing operation, the phase and the safe message the other side published, such as `greetings.Greeter.greet` and `A greeting needs a name`, and `description` returns that message. When a Swift implementation throws, the caller receives the operation it implements and `String(describing:)` of the error as the message.

🍎 **Swift · Catch a PolyGlue Error**

```swift
do {
    _ = try store.count()
} catch let error as PolyGlueRuntimeError {
    print(error.status == .missingService)
}
```

Its `status` is a `PolyGlueStatus`, such as `.missingService` or `.invalidArgument`. Throw `PolyGlueRuntimeError(.invalidState)` from your implementation to report a specific status. Any other error becomes `.providerFailed`.

### 🚨 Calls Without `try`

Some calls never fail in practice, such as formatting a label. Computed properties, view code and many closures cannot throw, so add `@swift.nothrow` to the interface or to single operations.

📄 **IDL · Describe Labels That Are Not Expected to Fail**

```idl
@swift.nothrow
interface TextFormat +cpp {
    static upper(text: string): string;
}

interface Price +cpp {
    @swift.nothrow
    static create(cents: int64): Price;

    @swift.nothrow
    label(): string;

    split(parts: int32): int64;
}
```

🟦 **C++ · Format a Label**

```cpp
#include <algorithm>
#include <cctype>
#include <demo/TextFormat.hpp>

std::string demo::TextFormat::upper(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char letter) { return static_cast<char>(std::toupper(letter)); });
    return text;
}
```

🍎 **Swift · Use a Label in a Computed Property**

```swift
struct MenuLine {
    let name: String
    let price: Price

    var text: String { "\(TextFormat.upper(text: name)): \(price.label())" }
}
```

`split` has no annotation, so it still needs `try`.

If a marked call fails anyway, the app stops with `fatalError`, because Swift has no way to receive the error. The crash report names the operation and the reason, such as `demo.TextFormat.upper failed during provider with providerFailed (13): A label needs a text`. Keep `throws` on every call that depends on input, files or the network. An error thrown by a closure you pass to a marked call stops the app too.

- The annotation changes only Swift. Other languages report the failure as before.
- Async operations always stay `async throws`, because a cancelled call throws.
- An interface that Swift can implement cannot use it, so the interface needs markers such as `+cpp` without `+swift`. Static operations can always use it.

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
| `array<T>` | `[T]` |
| `list<T>` | `[T]` |
| `set<T>` | `Set<T>` |
| `map<K, V>` | `[K: V]` |
| record | `struct` |
| enum | `enum` with `Int32` raw values and camelCase cases |
| flags | `OptionSet` with a `UInt32` raw value and camelCase members |
| variant | `enum` with associated values |
| `date` | `DateComponents` with `year`, `month` and `day` |
| `time` | `DateComponents` with `hour`, `minute`, `second` and `nanosecond` |
| `timestamp` | `Date` |
| `duration` | `TimeInterval` in seconds |
| `uuid` | `Foundation.UUID` |
| interface | `protocol`, or an `open class` when Swift only calls it |
| callback | A closure |
| `Stream<T>` | `AsyncThrowingStream<T, any Error>` |
| `DataView`, `MutableDataView` | `Data`, `inout Data` |
| `DataRef` | `PolyGlueData` |
| `WeakRef<T>` | `PolyGlueWeakRef<T>` |
| `Result<T, E>` | `Result<T, E>` when `E` is an enum, or a record or variant of the same module, otherwise `PolyGlueResult<T, E>` |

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

Records are structs. Fields with a default and optional fields can be left out.

Records, variants, enums and flags are `Hashable`, so you can compare them with `==` and keep them in a `Set` or as `Dictionary` keys. Two records are equal when every field is equal. Lists, maps, optionals and results compare their contents. Every NaN equals every other NaN, `0.0` differs from `-0.0`, and text compares by its exact Unicode scalars, so `"é"` written as one scalar differs from `"e"` plus an accent. Equal values always have the same hash. A record that holds an interface, a callback, a `PolyGlueData` or a `PolyGlueWeakRef`, at any depth, is not `Hashable`, because those fields are references, not values.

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
let event = Event(day: DateComponents(year: 2024, month: 2, day: 29), at: Date(), length: 90)
let when: Date = event.at
let minutes = event.length / 60
```

These are the types of Foundation, so they work with calendars, formatters and date pickers.

- **`date`:** A calendar day from year 1 to 9999. Only `year`, `month` and `day` count, so a time zone never moves the day.
- **`time`:** A time of day, such as `DateComponents(hour: 9, minute: 30)`. The hour is required.
- **`timestamp`:** An instant, sent to C++ as the nearest microsecond.
- **`duration`:** A number of seconds, sent to C++ as the nearest nanosecond.

A day that does not exist, or a value C++ cannot hold, fails the call with `.conversionFailed`.

🍎 **Swift · Turn a Day Into a `Date` for a Calendar**

```swift
let start: Date? = Calendar.current.date(from: event.day)
```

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

Swift finds two texts equal when they show the same characters, such as an accented letter written in two ways, while C++ tells them apart. When C++ sends a set or map with two such keys, the call fails with `.conversionFailed` instead of losing one of them.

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

#### 📇 Constants of an Interface

Constants of an interface are static members, such as `BannerKind.large`. When Swift can implement the interface and it also has operations, they are in the enum with the suffix `Statics`, such as `ClockStatics.zone`. The [IDL feature guide](../idl-feature-guide.md#-constants-of-an-interface) shows the IDL and every language.

### 📞 Callbacks

A callback is a Swift closure type with the name of the IDL. `Progress` below is `@Sendable (Int64, Int64) throws -> Bool`. Foundation has a `Progress` too, so a file that imports both writes the closure type, or the name with its module, such as `Callbacks.Progress`. A scoped callback, the default, can only be called during the call, and Swift does not let you keep it. A callback marked `@ownership("retained")` is `@escaping`, so its receiver may keep it and call it later. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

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

A Swift implementation receives callbacks from C++ the same way. A scoped closure that C++ keeps past its call fails with `.staleHandle`, and a status a closure throws reaches the caller.

#### 🧾 Interfaces in Callbacks

A callback takes and returns interface references. A closure may keep a reference it receives after the call. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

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
let audited = try downloader.audit(total: 5) { receipt in
    try receipt.total() == 5
}

let receipt = try downloader.issue(total: 9)
let settled = try downloader.settle(total: 9) { _ in receipt }
```

🍎 **Swift · Read the Receipt a C++ Closure Returns**

```swift
func settle(total: Int64, issue: Issue) throws -> Int64 {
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
func tagger(prefix: String) throws -> Label {
    { value in prefix + value }
}
```

🍎 **Swift · Call the Returned Pacer Later**

```swift
let pace = try downloader.pacer(step: 2)
let goesOn = try pace(1, 3)
```

#### ❔ Optional Callbacks

An operation can take an optional callback as an optional closure. Pass `nil` for no callback. A present closure has the lifetime of its parameter. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

📄 **IDL · Describe an Uploader That Takes an Optional Label**

```idl
interface Uploader +swift {
    relabel(text: string, label: optional<Label>): string;
}
```

🍎 **Swift · Name the Text With an Optional Closure**

```swift
func relabel(text: String, label: Label?) throws -> String {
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
func survey(size: Int64, survey: Survey) throws -> Int64 {
    try survey(size) { done, _ in done % 2 == 1 }
}

func brand(brand: Brand) throws -> String {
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

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback is not `Hashable` and has no `==`.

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

func labels(prefixes: [String]) throws -> [Label] {
    prefixes.map { prefix in { value in prefix + value } }
}

func attempt(prefix: String) throws -> Result<Label, Refusal> {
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

func boards(prefixes: [String]) throws -> [String: Label] {
    Dictionary(uniqueKeysWithValues: prefixes.map { prefix in (prefix, { @Sendable value in prefix + value }) })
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

An async operation takes callbacks too, as `@escaping` closures, because the operation runs after the call that starts it returns. The operation keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread meanwhile, and a call after that fails with `.staleHandle`. An async operation also takes optional callbacks and completes with a callback that the caller owns.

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

#### ⏳ Async Callbacks

An `async callback` is an `async throws` closure. It is always `@escaping`, because its answer may arrive after the call that received it. A `Task` that a synchronous implementation starts can only call it when the parameter is `@ownership("retained")`. The [IDL feature guide](../idl-feature-guide.md#-async-callbacks) shows a full example in every language.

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

A result can also be a parameter, a record field, a list element, an optional payload or part of an async operation's values. A result whose failure is an enum, a record or a variant is the `Result` of Swift. A failure must be an `Error` in Swift. A `String` or a number is not one, and neither is a record of another module that never uses it as a failure itself. A result with such a failure is a `PolyGlueResult`, such as `PolyGlueResult<Void, String>` when the success is `void`.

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

let settled = try timeline.settle(done: .success(()))
```

These snippets come from [examples/apple/timeline](../../examples/apple/timeline), where C++ reviews the verdict and a Swift attendee receives one from C++.

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueWeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or `nil` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value, a `Result` value and a stream item, in synchronous and async operations. This code comes from [examples/apple/callbacks](../../examples/apple/callbacks).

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

You can weaken a reference that another language implements, such as the receipt C++ returned. Weakening a Swift implementation fails with `.invalidArgument`, because Swift can hold it with `weak`. A weak reference can also name an interface of a module you import, because the module that declares an interface generates its weak functions.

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
func members(crowd: Crowd) throws -> AsyncThrowingStream<PolyGlueWeakRef<Receipt>, any Error> {
    AsyncThrowingStream { continuation in
        for member in crowd.members {
            continuation.yield(member)
        }

        continuation.finish()
    }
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

The base can also come from a module you import, such as a repository `Stopwatch` that inherits the domain `Clock`. The domain module cannot know the stopwatch, so a clock it returns, such as the one in its service slot, does not cast with `as?`. `ServiceRegistry.cast(_:to:)` asks the implementation instead, as `std::dynamic_pointer_cast` does in C++. This code comes from [examples/apple/modules](../../examples/apple/modules).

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

Each concrete generic record is its own struct. It has the name of its `specialize` line, such as `TagPage` for `specialize Page<Tag> as TagPage;`, or else a name made of its types, such as `PageInt32` for `Page<int32>`. This code comes from [examples/apple/generics](../../examples/apple/generics).

🍎 **Swift · Get a Page of Tags**

```swift
let tags: TagPage = try catalog.tags(page: 4)
print(tags.items.map(\.label))
```

### 🛑 Cancellation

An async method is cancelled with its task, whether you call it or implement it. A task that is already cancelled throws `CancellationError` before the implementation runs. A download that ended before the cancel keeps its result. This code comes from [examples/apple/cancellation](../../examples/apple/cancellation).

📄 **IDL · Describe Downloads That Swift Can Cancel**

```idl
interface Downloads +cpp {
    static shared(): Downloads;
    async download(size: int32): int32;
}
```

🍎 **Swift · Cancel a Download With Its Task**

```swift
let download = Task { try await Downloads.shared().download(size: 0) }
download.cancel()

do {
    print(try await download.value)
} catch is CancellationError {
    print("the download was cancelled")
}
```

### 🌊 Streams

A `Stream<T>` result is an `AsyncThrowingStream<T, any Error>`, which you read once with `for try await`. Swift asks for one item at a time, so the producer never runs ahead. Cancelling the reading task stops the producer, and so does letting go of the stream after you leave the loop. A stream that fails throws a `PolyGlueRuntimeError` with its status, whose `description` is the message the producer gave. This code comes from [examples/apple/streams](../../examples/apple/streams).

🍎 **Swift · Read Each Reading From a Stream**

```swift
for try await reading in try sensor.readings(count: 5) {
    print(reading.label)
}
```

A Swift implementation returns an `AsyncThrowingStream`. PolyGlue reads it in a task and waits for the reader's demand. When the reader leaves, PolyGlue cancels that task, so a sequence that waits for its next item stops. A sequence that throws ends the stream with its status and passes its message to the reader. An `async` operation that returns a stream is an `async` method that returns the `AsyncThrowingStream`.

🍎 **Swift · Send Numbers as a Stream**

```swift
func numbers(count: Int32) throws -> AsyncThrowingStream<Int64, any Error> {
    AsyncThrowingStream { continuation in
        for value in 1...Int64(count) { continuation.yield(value) }
        continuation.finish()
    }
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
func shots() throws -> AsyncThrowingStream<Shot, any Error> {
    let photo = try PolyGlueData.copy(Data([1, 2]))

    return AsyncThrowingStream { continuation in
        continuation.yield(Shot(label: "shot 0", photo: photo))
        continuation.finish()
    }
}
```

🍎 **Swift · Read the Shots C++ Streams**

```swift
for try await shot in try sensor.shots(count: 2) {
    print(shot.label, try shot.photo.bytes())
}
```

### ✏️ Custom Names

`@c.name` changes only names in C, and the Swift API stays the same. `@swift.name` renames a Swift declaration, and on a method it can set the argument labels too, such as `@swift.name("index(of:in:)")`. `@swift.label("to")` sets the label of one parameter, and `_` removes it. A name with the wrong number of labels fails with `SWIFT_NAME`.

📄 **IDL · Describe a Store With Custom Swift Names**

```idl
@swift.name("AccountStore")
interface Store +cpp {
    static create(): Store;

    @swift.name("index(of:in:)")
    position(name: string, group: string): int32;

    move(@swift.label("to") shelf: string): void;
}
```

🍎 **Swift · Use the Store by Its Custom Names**

```swift
let accounts = try AccountStore.create()
let index = try accounts.index(of: "Ana", in: "staff")
try accounts.move(to: "top")
```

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

🍎 **Swift · Implement the Camera**

```swift
final class SwiftCamera: Camera, Sendable {
    @available(iOS 99.0, macOS 99.0, *)
    func capture(frame: Frame) throws -> Frame {
        frame
    }

    func size() throws -> Int32 {
        3
    }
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

    func measure(photo: Data) throws -> UInt32 {
        photo.reduce(0) { $0 + UInt32($1) }
    }

    func brighten(photo: inout Data) throws {
        photo = Data(photo.map { $0 + 10 })
    }

    func pin(photo: PolyGlueData) throws {
        lock.withLock { pinned = photo }
    }

    func print(size: Int32) throws -> PolyGlueData {
        try PolyGlueData.copy(Data((0..<UInt8(size)).map { 7 + $0 }))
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
    try PolyGlueData.copy(Data(try photo.bytes().map { $0 + 1 }))
}
```

🍎 **Swift · Develop a Photo in C++**

```swift
let photo = try await planner.develop(photo: try PolyGlueData.copy(Data([1, 2, 3])))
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
let album = try await planner.album(proof: Proof(photo: try PolyGlueData.copy(Data([4, 5, 6])), caption: "noon"))
```

🍎 **Swift · Tint a Photo in a Closure**

```swift
let tinted = try timeline.tint { photo, shade in
    let offset = try shade.bytes()[0]
    photo = Data(photo.map { $0 + offset })
    return try PolyGlueData.copy(Data([4, 2]))
}
```

## 🚀 Next Steps

- [Getting started](../getting-started.md)
- [Call code across languages](../cross-layer-calls.md)
- [IDL feature guide](../idl-feature-guide.md)
- Runnable examples: [examples/apple/registry](../../examples/apple/registry), [examples/apple/async](../../examples/apple/async) and the other folders in [examples/apple](../../examples/apple).
