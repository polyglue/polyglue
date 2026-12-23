# 🅾️ PolyGlue for Objective-C

PolyGlue reads your IDL files and your `module.yaml` and writes Objective-C headers and Objective-C++ sources for them. With these files, Objective-C code can call an interface written in C++, and C++ can call an interface written in Objective-C, inside the same process. Swift can import the same generated module. This page shows how to generate the files, build them, implement and call an interface, and what each IDL feature looks like in Objective-C.

## 🛠️ Generate and Build

Put your IDL files in an `idl` folder and add a `module.yaml` next to it. This one declares the `objc` target for the Objective-C side and the `cpp` target for the C++ side.

📄 **YAML · Declare the Calculator Module**

```yaml
module:
  name: calculator
targets:
  objc:
    module: AppCalculator
    prefix: Calc
  cpp: {}
```

`targets.objc.module` is the Clang module name you import. `targets.objc.prefix` is added in front of every Objective-C type and function name. Without them, the module and the prefix are both the module name in PascalCase, such as `Calculator`.

Generate every declared target from the repository root.

💻 **Shell · Generate the Code**

```bash
uv run --locked polyglue generate --config calculator/module.yaml
```

This writes `calculator/generated/objc` and `calculator/generated/cpp`. Use `--target objc` to generate one target and `--output <dir>` to write it somewhere else.

The Objective-C bundle contains these files:

- `objc/calculator-objc.h`: the umbrella header that imports everything.
- `objc/*.h` and `objc/*.mm`: one header and one source for each record, interface and array type.
- `objc/module.modulemap`: the Clang module, so you can write `@import AppCalculator;`.
- `support/`: the PolyGlue runtime that your app compiles together with the bindings.

The generated module map looks like this.

📄 **Module Map · Read the Generated Module Map**

```text
module AppCalculator {
    umbrella header "calculator-objc.h"
    exclude header "records-private.h"
    export *
}
```

Build with CMake. Compile the generated `.mm` files with ARC, add the generated `objc` folder to the include path and link `polyglue::objc`. The C++ provider links `polyglue::cpp` and includes the C++ bundle.

🛠️ **CMake · Add the Generated Code to Your CMake Project**

```cmake
cmake_minimum_required(VERSION 3.25)
project(CalculatorApp LANGUAGES C CXX OBJC OBJCXX)

set(objc_bundle "${CMAKE_CURRENT_SOURCE_DIR}/calculator/generated/objc")
set(cpp_bundle "${CMAKE_CURRENT_SOURCE_DIR}/calculator/generated/cpp")

add_subdirectory("${objc_bundle}/support" support)
include("${objc_bundle}/support/objc/objc-target.cmake")

file(GLOB generated_sources CONFIGURE_DEPENDS "${objc_bundle}/objc/*.mm")
add_library(objc-bindings STATIC ${generated_sources})
target_include_directories(objc-bindings PUBLIC "${objc_bundle}/objc")
target_compile_options(objc-bindings PRIVATE -fobjc-arc)
target_link_libraries(objc-bindings PUBLIC polyglue::objc)
set_target_properties(objc-bindings PROPERTIES OBJCXX_STANDARD 20)

add_library(calculator-core STATIC calculator-core.cpp)
target_include_directories(calculator-core PRIVATE "${cpp_bundle}")
target_link_libraries(calculator-core PUBLIC polyglue::cpp)
set_target_properties(calculator-core PROPERTIES CXX_STANDARD 20)

add_executable(calculator-app main.m objc-calculator.m)
target_compile_options(calculator-app PRIVATE -fobjc-arc -fmodules)
target_link_libraries(calculator-app PRIVATE objc-bindings calculator-core)
```

Then configure, build and run.

💻 **Shell · Build and Run the App**

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/calculator-app
```

For the iOS simulator, add `-DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator` and your deployment target to the first command. The [Objective-C workflow](../../.github/workflows/objective-c.yml) shows the full commands that CI runs on macOS and in the iOS simulator.

## 🔌 Create and Call C++ Objects

An interface marked `+cpp` is implemented in C++. Objective-C sees a class that it can call but not implement. A `static` factory is a class method, so you create the object on the class itself, with no registration. ARC releases the object when you no longer use it.

🅾️ **Objective-C · Create a Greeter and Greet Someone**

```objc
NSError *error = nil;
GreetingsGreeter *greeter = [GreetingsGreeter create:@"Hello" error:&error];
GreetingsGreeting *greeting = [greeter greet:@"Ana" error:&error];

int32_t count = 0;
[greeter announce:[[ObjcGreetingListener alloc] init] name:@"Bia" result:&count error:&error];
```

An interface marked `+objc` is a protocol that Objective-C implements. Pass your object as an ordinary argument, and C++ calls it back during the call. Only a language that may implement an interface gets `set` on its service class, so a `+cpp` interface has `get` but no `set` in Objective-C. An Objective-C implementation can take and return interfaces: it receives a C++ object as an ordinary value, and ARC releases it like any other object. This code comes from [examples/greetings](../../examples/greetings).

An interface can also sit inside a record or an optional, in arguments and results. The objects in a record you pass stay alive until the call returns, and ARC releases the objects in a returned record. This code comes from [examples/subscriptions](../../examples/subscriptions).

🅾️ **Objective-C · Subscribe to the News Feed**

```objc
SubscriptionsNewsFeed *feed = [SubscriptionsNewsFeed createWithError:&error];
SubscriptionsSubscription *subscription = [[SubscriptionsSubscription alloc] initWithTopic:@"news" reader:[[ObjcReader alloc] init]];
int32_t subscribed = 0;
[feed subscribe:subscription fallback:nil result:&subscribed error:&error];
```

## 🧩 Implement and Call an Interface

This example uses one IDL file, `calculator/idl/calculator.idl`.

📄 **IDL · Describe a Calculator That Adds Two Numbers**

```idl
record Operands {
    leftValue: int32;
    rightValue: int32;
}

record Answer {
    value: int64;
    nonnegativeRight: bool;
    ratio: float32;
    precision: float64;
}

interface Calculator {
    sum(input: Operands): Answer;
    reset(): void;
}
```

With the prefix `Calc`, Objective-C gets the classes `CalcOperands` and `CalcAnswer`, the protocol `CalcCalculator` and the service class `CalcCalculatorService`. The service class sets your implementation for every other layer and gets the implementation another layer set.

### 🧩 Call a C++ Implementation from Objective-C

An interface marked `+cpp` is implemented in C++, and Objective-C calls its static operations as class methods. This comes from [examples/greetings](../../examples/greetings).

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

In Objective-C, call the factory and use the object. This comes from [greetings-check.m](../../examples/greetings/objc/greetings-check.m).

🅾️ **Objective-C · Greet Someone With the C++ Greeter**

```objc
NSError *error = nil;
GreetingsGreeter *greeter = [GreetingsGreeter create:@"Hello" error:&error];
GreetingsGreeting *greeting = [greeter greet:@"Ana" error:&error];
NSLog(@"%@", greeting.text);
```

ARC frees `greeter` when you no longer use it.

### 🧩 Call an Objective-C Provider from C++

Implement the protocol in a normal Objective-C class. Return `nil` or `NO` and set the error to report a failure.

🅾️ **Objective-C · Implement the Calculator in Objective-C**

```objc
@interface ObjcCalculator : NSObject <CalcCalculator>
@end

@implementation ObjcCalculator

- (CalcAnswer *)sum:(CalcOperands *)input error:(NSError **)error {
    if (input.leftValue < 0) {
        if (error != NULL) {
            *error = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusProviderFailed userInfo:nil];
        }
        return nil;
    }

    int64_t total = (int64_t)input.leftValue + input.rightValue;
    return [[CalcAnswer alloc] initWithValue:total nonnegativeRight:input.rightValue >= 0 ratio:1.0f precision:1.0];
}

- (BOOL)resetWithError:(NSError **)error {
    return YES;
}

@end
```

Set the object as the calculator service.

🅾️ **Objective-C · Set the Calculator and Ask C++ to Call It**

```objc
NSError *error = nil;
[CalcCalculatorService set:[[ObjcCalculator alloc] init] error:&error];

call_calculator();
```

C++ gets the service and calls the Objective-C object like any C++ object.

🟦 **C++ · Call the Objective-C Calculator From C++**

```cpp
class CalculatorCaller {
   public:
    static polyglue::Status call() {
        return polyglue::StatusGuard::run([] {
            const auto calculator = polyglue::ServiceRegistry::get<calculator::Calculator>();
            return calculator->sum({2, 3}).value == 5 ? polyglue::Status::Ok : polyglue::Status::InternalError;
        });
    }
};

extern "C" polyglue_status call_calculator(void) {
    return CalculatorCaller::call();
}
```

The slot keeps the Objective-C object until another implementation replaces it or `clearWithError:` empties the slot. PolyGlue calls your provider on the thread that makes the call and does not move it to the main thread. Your provider must accept calls, and its final release, on that thread.

### 🚨 Errors

Every generated method takes an `NSError **` as its last argument. On failure it returns `nil` or `NO` and fills the error. The error domain is `PolyGlueObjcErrorDomain` and the code is a `PolyGlueStatus` such as `PolyGlueStatusProviderFailed` or `PolyGlueStatusInvalidArgument`. Swift imports these errors as `ObjcStatus`, so `catch ObjcStatus.providerFailed` works. When a provider throws an exception, in any language, the caller gets `PolyGlueStatusProviderFailed`. An Objective-C provider that sets an error from `PolyGlueObjcErrorDomain` passes its code through, and any other error becomes `PolyGlueStatusProviderFailed`. Exceptions never cross from one language into another. A failed call also carries the details the other side published: `localizedDescription` is the safe message, and `userInfo[PolyGlueObjcErrorOperationKey]` and `userInfo[PolyGlueObjcErrorPhaseKey]` name the failing operation and phase. An Objective-C implementation's error reaches the caller with its `localizedDescription` as the message.

## 🍎 Use It from Swift

Swift imports the same Clang module. The generated headers carry Swift names, so the prefix disappears and methods throw. Pass the generated `objc` folder to `swiftc` with `-I`, and the support headers with `-Xcc -I`.

🍎 **Swift · Implement the Calculator in Swift**

```swift
import AppCalculator
import Foundation

final class SwiftCalculator: NSObject, Calculator {
    func sum(_ input: Operands) throws -> Answer {
        let total = Int64(input.leftValue) + Int64(input.rightValue)
        return Answer(value: total, nonnegativeRight: input.rightValue >= 0, ratio: 1, precision: 1)
    }

    func reset() throws {}
}
```

The service class becomes `CalculatorService` in Swift, and its methods throw.

🍎 **Swift · Get the Calculator and Swap in the Swift One**

```swift
let calculator = try CalculatorService.get()
let answer = try calculator.sum(Operands(leftValue: 2, rightValue: 3))

try CalculatorService.set(SwiftCalculator())
```

Your own C functions, such as `set_cpp_calculator_service`, need their own module map or bridging header so Swift can see them. PolyGlue also has a separate Swift target that does not go through Objective-C.

### ✏️ Control the Swift Names

The Swift names drop the class prefix and the affixes that `targets.objc.naming` adds, so with a `Protocol` suffix for interfaces `DEMStoreProtocol` is `Store` in Swift. An explicit `@objc.name` keeps its spelling. Change this under `targets.objc.swift_names`:

📄 **YAML · Choose the Prefix for Generated Names**

```yaml
targets:
  objc:
    prefix: DEM
    swift_names:
      remove_prefix: false
      remove_suffix: false
```

`remove_prefix: false` keeps the class prefix on the Swift type names, and `remove_suffix: false` keeps the naming suffix. `enabled: false` removes the Swift importer names from the headers, so Swift sees every declaration under its Objective-C spelling. [examples/apple/objc/swift-names](../../examples/apple/objc/swift-names) type-checks both spellings in CI.

## 🗂️ Set and Use Services

Every interface has one service slot for the whole app. Each interface gets a generated service class, `<Prefix><Name>Service`. With the prefix `Calc`, that is `CalcCalculatorService`. Set your implementation so other layers can use it, and get services that other layers set.

🅾️ **Objective-C · Set the Calculator and Get It Back**

```objc
NSError *error = nil;
[CalcCalculatorService set:[[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()] error:&error];

id<CalcCalculator> calculator = [CalcCalculatorService getWithError:&error];
CalcAnswer *answer = [calculator sum:[[CalcOperands alloc] initWithLeftValue:2 rightValue:3] error:&error];
```

`getWithError:` returns an object that reaches the implementation in the slot at the time of each call, in whatever language it lives. A call made while the slot is empty fails with `PolyGlueStatusMissingService`. The last set wins, `clearWithError:` empties the slot and never brings back an earlier implementation, and `containsWithError:` tells you whether the slot holds an implementation right now.

Other languages call your implementation from their own threads, so protect its data with `@synchronized` or another lock. After the data changes, call `notifyWithError:`. Observers get a block on the dispatch queue they choose after every set, clear and notify. Keep the observation while you want signals, and call `close` to stop.

🅾️ **Objective-C · Log Whenever the Calculator Changes**

```objc
dispatch_queue_t queue = dispatch_get_main_queue();
PolyGlueObjcServiceObservation *observation = [CalcCalculatorService observeOnQueue:queue handler:^{
    NSLog(@"the calculator changed");
} error:&error];
```

Swift sees the class as `CalculatorService` with throwing methods, such as `try CalculatorService.get()` and `try CalculatorService.contains()`. The full example is [calculator-check.m](../../examples/apple/objc/calculator-check.m). [Call code across languages](../cross-layer-calls.md#-service-slots) implements a media player with `AVAudioPlayer`, and C++ controls it.

### 🗂️ Create a Service on First Use

Name your Objective-C class in the IDL, and PolyGlue creates it the first time any language calls through the empty slot. C++ can call it before any Objective-C code runs, and nobody sets it.

📄 **IDL · Name the Objective-C Device Name Class**

```text
@objc.implementation("ObjcDeviceName")
interface DeviceName {
    name(): string;
}
```

🅾️ **Objective-C · Implement the Device Name**

```objc
@interface ObjcDeviceName : NSObject <PKDeviceName>
@end

@implementation ObjcDeviceName

- (nullable NSString *)nameWithError:(NSError **)error {
    return @"My Mac";
}

@end
```

🟦 **C++ · Ask for the Device Name Before Objective-C Runs**

```cpp
auto name = polyglue::ServiceRegistry::get<player::DeviceName>()->name();
```

PolyGlue finds the class by name with `[[ObjcDeviceName alloc] init]`, so the class needs a working `init`. The first call fails with `PolyGlueStatusMissingService` when the class is not in the app, with `PolyGlueStatusIncompatibleContract` when it does not conform to the protocol and with `PolyGlueStatusProviderFailed` when `init` returns `nil`. The error message names the class and the reason, such as `The Objective-C class ObjcRecorder named for player.Recorder is not in the app`.

The generated `.mm` files declare the class while the app loads. When you link them from a static library, add `-ObjC` to the app's linker flags, so the linker keeps them. [player-check.m](../../examples/player/apple/objc/player-check.m) calls the service from C++ first. [Create an implementation on first use](../cross-layer-calls.md#-create-an-implementation-on-first-use) has the rules.

## 🔢 Types

| IDL type | Objective-C type |
| --- | --- |
| `bool` | `BOOL` |
| `int8`, `int16`, `int32`, `int64` | `int8_t`, `int16_t`, `int32_t`, `int64_t` |
| `uint8`, `uint16`, `uint32`, `uint64` | `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t` |
| `float32` | `float` |
| `float64` | `double` |
| `string` | `NSString *` |
| `bytes` | `NSData *` |
| `enum` | `NS_CLOSED_ENUM` with an `int32_t` raw value |
| `flags` | `NS_OPTIONS` with a `uint32_t` mask |
| `record` | Immutable class, such as `DemoSettings *` |
| `optional<T>` | Nullable object. Scalars, enums and flags become `NSNumber *` |
| `array<T>` | Generated array class, such as `DemoInt32Array *` |
| `list<T>` of scalars | `NSArray<NSNumber *> *` |
| `list<string>` | `NSArray<NSString *> *` |
| `list<bytes>` | `NSArray<NSData *> *` |
| `list<T>` of enums or flags | `NSArray<NSNumber *> *` with checked raw values |
| `list<T>` of records, interfaces or lists | `NSArray`, such as `NSArray<DemoBook *> *` |
| `list<optional<T>>` | `NSArray<id> *`, with `NSNull` for an absent element |
| `Result<T, E>` | Generated result class, such as `DemoBookFaultResult *` |
| `set<K>` | `NSSet`, such as `NSSet<NSString *> *`. Numbers, booleans and enums are `NSNumber *` |
| `map<K, V>` | `NSDictionary`, such as `NSDictionary<NSString *, NSNumber *> *`, with `NSNull` for an absent optional value |
| `variant` | Immutable tagged class, such as `DemoEntry *`, with a tag enum such as `DemoEntryTag` |
| `date` | `PolyGlueDate *`, a calendar date from 0001-01-01 to 9999-12-31 |
| `timestamp` | `PolyGlueTimestamp *`, exact UTC microseconds with an `NSDate` conversion |
| `duration` | `PolyGlueDuration *`, exact nanoseconds with an `NSTimeInterval` conversion |
| `uuid` | `NSUUID *` |
| `interface` | Protocol, such as `id<DemoStore>` |

## ✨ Features

The examples below use a module named `demo` without `targets.objc` settings. So the Clang module and the prefix are both `Demo`.

### 📦 Records and Field Defaults

A record becomes an immutable class, and a record with field defaults also gets a `make` factory that takes only the fields without defaults.

📄 **IDL · Describe Settings With Default Values**

```idl
record Settings {
    retries: int32 = 3;
    name: string = "main";
    owner: uint64;
}
```

🅾️ **Objective-C · Create Full, Default and Custom Settings**

```objc
DemoSettings *full = [[DemoSettings alloc] initWithRetries:5 name:@"backup" owner:7];
DemoSettings *defaults = [DemoSettings makeWithOwner:7 configure:nil];
DemoSettings *custom = [DemoSettings makeWithOwner:7 configure:^(DemoSettingsOptions *fields) {
    fields.retries = 5;
}];
```

The optional block changes the other fields and runs before the factory returns. Records copy mutable inputs such as `NSMutableString`, and you compare them with `isEqual:`.

### 🔤 Text and Bytes

`string` becomes `NSString *` and `bytes` becomes `NSData *`.

📄 **IDL · Describe a Store That Echoes Text and Bytes**

```idl
interface Store {
    text(input: string): string;
    binary(input: bytes): bytes;
}
```

🅾️ **Objective-C · Send Text and Bytes and Get Them Back**

```objc
NSError *error = nil;
NSString *text = [store text:@"Olá" error:&error];
NSData *data = [store binary:[NSData dataWithBytes:"\x00\xff" length:2] error:&error];
```

Text keeps the exact characters, including an embedded NUL. A string with broken UTF-16 fails with `PolyGlueStatusInvalidArgument`.

### 🏷️ Enums

An enum becomes an `NS_CLOSED_ENUM`, and a method that returns one returns `BOOL` and writes the value to `result`.

📄 **IDL · Describe Whether Someone Is Busy or Idle**

```idl
enum Availability { Idle = 0, Busy = 1 }

interface Store {
    availability(input: Availability): Availability;
}
```

🅾️ **Objective-C · Send an Availability and Read the Answer**

```objc
DemoAvailability availability = DemoAvailabilityIdle;
if ([store availability:DemoAvailabilityBusy result:&availability error:&error]) {
    NSLog(@"availability %d", availability);
}
```

A value that the enum does not declare fails the call. It fails with `PolyGlueStatusInvalidArgument` as an argument and with `PolyGlueStatusInvalidDescriptor` as a result.

### 🚩 Flags

Flags become `NS_OPTIONS`, so you combine them with `|`.

📄 **IDL · Describe Read and Write Sharing Rights**

```idl
flags Sharing { None = 0, Read = 1, Write = 2 }

interface Store {
    sharing(input: Sharing): Sharing;
}
```

🅾️ **Objective-C · Ask for Read and Write and Check Write**

```objc
DemoSharing sharing = DemoSharingNone;
BOOL ok = [store sharing:DemoSharingRead | DemoSharingWrite result:&sharing error:&error];
if (ok && (sharing & DemoSharingWrite) != 0) {
    NSLog(@"writable");
}
```

A bit that the flags do not declare fails the call.

### ❔ Optionals

`optional<T>` becomes a nullable object, with scalars, enums and flags boxed in `NSNumber`.

📄 **IDL · Describe a Store That May Find a Number**

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

🅾️ **Objective-C · Look Up a Key That May Be Missing**

```objc
NSNumber *found = nil;
if ([store find:@"key" result:&found error:&error] && found != nil) {
    NSLog(@"found %d", found.intValue);
}
```

A method with an optional result returns `BOOL`, and `YES` with a `nil` result means the value is absent. A box of the wrong kind or out of range, such as `@(-1)` for a `uint64`, fails with `PolyGlueStatusInvalidArgument`.

### 📋 Arrays

`array<T>` becomes a generated immutable class for that element type, such as `DemoInt32Array`.

📄 **IDL · Describe a Store That Sums Numbers**

```idl
interface Store {
    sum(values: array<int32>): array<int32>;
}
```

🅾️ **Objective-C · Send an Array of Numbers**

```objc
const int32_t values[] = {1, 2, 3};
DemoInt32Array *input = [[DemoInt32Array alloc] initWithValues:values count:3 error:&error];
DemoInt32Array *output = [store sum:input error:&error];
for (NSUInteger index = 0; index < output.count; ++index) {
    NSLog(@"%d", [output valueAtIndex:index]);
}
```

The initializer copies your buffer. An index outside `count` raises `NSRangeException`, and `array<bool>` takes `uint8_t` values that must be `0` or `1`.

### 📋 Lists

Lists of scalars, text and bytes become `NSArray`, with scalar elements boxed in `NSNumber`.

📄 **IDL · Describe a Store That Echoes Lists**

```idl
interface Store {
    numbers(values: list<int32>): list<int32>;
    names(values: list<string>): list<string>;
    blobs(values: list<bytes>): list<bytes>;
}
```

🅾️ **Objective-C · Send Lists of Numbers, Names and Data**

```objc
NSArray<NSNumber *> *numbers = [store numbers:@[@1, @2, @3] error:&error];
NSArray<NSString *> *names = [store names:@[@"first", @"", @"first"] error:&error];
NSArray<NSData *> *blobs = [store blobs:@[[NSData data]] error:&error];
```

Lists keep order, duplicates and empty elements. An element outside the declared range fails with `PolyGlueStatusInvalidArgument`.

Lists of enums and flags hold the raw values in `NSNumber`. Every element must be a declared value. An unknown value you pass fails with `PolyGlueStatusInvalidArgument`, and an unknown value from native code fails with `PolyGlueStatusInvalidDescriptor`.

Lists of records, interfaces and other lists hold the generated objects. An absent element of `list<optional<T>>` is `NSNull`.

📄 **IDL · Describe Books on a Shelf and a Catalog**

```idl
record Book { title: string; shelf: Shelf; }

interface Reader +cpp +objc { read(book: Book): int32; }

interface Catalog +cpp {
    static create(): Catalog;
    books(): list<Book>;
    tags(shelves: list<Shelf>): list<Tag>;
    visit(readers: list<Reader>, book: Book): int32;
    groups(values: list<list<Book>>): list<optional<Book>>;
}
```

🅾️ **Objective-C · Read the Books and Their Tags**

```objc
NSArray<DemoBook *> *books = [catalog booksWithError:&error];
NSArray<NSNumber *> *tags = [catalog tags:@[@(DemoShelfFront)] error:&error];
int32_t total = 0;
[catalog visit:@[[[ObjcReader alloc] init]] book:books[0] result:&total error:&error];
NSArray *firsts = [catalog groups:@[books, @[]] error:&error];
```

An element of the wrong class fails the whole call with `PolyGlueStatusInvalidArgument`. The call releases every element it had already converted, including Objective-C objects it had bound for C++.

### 🧾 Results

`Result<T, E>` becomes an immutable class named after its two types, such as `DemoBookFaultResult`. It has `isSuccess`, `value` and `error`, with `successWithValue:` and `failureWithError:` constructors. `Result<void, E>` has `success` instead of `successWithValue:`.

📄 **IDL · Describe a Book Search That Can Fail**

```idl
enum Fault { Missing = 1, Locked = 2 }

interface Catalog +cpp {
    find(title: string): Result<Book, Fault>;
    remove(title: string): Result<void, Fault>;
}
```

🅾️ **Objective-C · Find a Book and Check for a Fault**

```objc
DemoBookFaultResult *found = [catalog find:@"Dune" error:&error];

if (found == nil) {
    // A runtime failure, described by error.
} else if (found.isSuccess) {
    NSLog(@"%@", found.value.title);
} else if (found.error == DemoFaultLocked) {
    NSLog(@"Locked");
}
```

A business failure is a result object, and a runtime failure is a `nil` return with an `NSError`. An Objective-C implementation returns `[DemoBookFaultResult failureWithError:DemoFaultMissing]` for a business failure, and C++ receives a `polyglue::Result` failure. When it returns `nil` with an error instead, C++ receives a runtime error.

A result can also be a parameter, a record field, a list element or an optional payload. A list of results is an `NSArray` of result objects, and an element of another class fails the call with an `NSError`.

📄 **IDL · Describe a Verdict That Holds Results**

```idl
record Verdict {
    points: Result<int32, Mood>;
    note: Result<string, Point>;
    history: list<Result<int32, Mood>>;
    pending: optional<Result<void, Point>>;
}

interface Timeline +cpp {
    review(verdict: Verdict): Verdict;
    settle(done: Result<void, Point>): string;
}
```

🅾️ **Objective-C · Review a Verdict and Settle It**

```objc
TimelinePoint *corner = [[TimelinePoint alloc] initWithX:3 y:4];
NSArray<TimelineInt32MoodResult *> *history = @[[TimelineInt32MoodResult successWithValue:1], [TimelineInt32MoodResult failureWithError:TimelineMoodBusy]];
TimelineVerdict *verdict = [[TimelineVerdict alloc] initWithPoints:[TimelineInt32MoodResult successWithValue:4] note:[TimelineStringPointResult failureWithError:corner] history:history pending:nil];
TimelineVerdict *reviewed = [timeline review:verdict error:&error];
NSString *settled = [timeline settle:[TimelineVoidPointResult success] error:&error];
```

These snippets come from the [Objective-C timeline example](../../examples/apple/objc/timeline), where C++ reviews the verdict and an Objective-C guest receives one from C++.

### 🗺️ Sets and Maps

`set<K>` becomes an `NSSet` and `map<K, V>` an `NSDictionary`. A boolean, number or enum key or value is an `NSNumber`. Sets and maps can nest, sit in records and optionals, and hold records and lists as values.

📄 **IDL · Describe a Ledger of Tags and Totals**

```idl
interface Ledger +cpp {
    static create(): Ledger;
    tags(values: set<string>): set<string>;
    totals(values: map<string, int64>): map<string, int64>;
    groups(values: map<int32, set<string>>): map<int32, set<string>>;
}
```

🅾️ **Objective-C · Send a Set of Tags and a Map of Totals**

```objc
NSSet<NSString *> *tags = [ledger tags:[NSSet setWithObjects:@"caf\u00e9", @"cafe\u0301", nil] error:&error];
NSDictionary<NSString *, NSNumber *> *totals = [ledger totals:@{@"rent": @(-5), @"food": @7} error:&error];
```

Keys are compared exactly, with no Unicode normalization, so the composed and decomposed spellings of `café` stay two keys. A key or value of the wrong class, an integer out of range, a number passed as a boolean or an undeclared enum value fails with `PolyGlueStatusInvalidArgument`. A set or dictionary from the other language that repeats a key fails with `PolyGlueStatusInvalidDescriptor` instead of keeping one of the entries. Swift's importer bridges `NSSet<NSString *>` to `Set<String>`, and Swift `String` merges canonically equivalent spellings, so Swift code that needs exact string keys should use the `swift` target. The full example is [ledger-check.m](../../examples/apple/objc/ledger/ledger-check.m).

### 🔀 Variants

A variant becomes an immutable class with one factory per case. `tag` tells you which case it holds, and each case with a payload has a property that is `nil` or zero when another case is held.

📄 **IDL · Describe an Entry That Is Blank, a Count or a Note**

```idl
variant Entry {
    Blank;
    Count: int32;
    Note: string;
}
```

🅾️ **Objective-C · Check Which Kind of Entry You Have**

```objc
DemoEntry *entry = [DemoEntry note:@"Olá"];

switch (entry.tag) {
case DemoEntryTagBlank:
    break;
case DemoEntryTagCount:
    NSLog(@"%d", entry.count);
    break;
case DemoEntryTagNote:
    NSLog(@"%@", entry.note);
    break;
}
```

Swift sees `Entry.note("Olá")` and `entry.tag == .note`. Two variants are equal when they hold the same case with an equal payload. Records, variants and results compare floats by their bits, directly and inside lists, maps and optional values: every NaN is equal and `+0` differs from `-0`. A tag that the native side never declared fails the call with `PolyGlueStatusInvalidDescriptor`.

### 📅 Dates, Timestamps and Durations

`date`, `timestamp` and `duration` become the support classes `PolyGlueDate`, `PolyGlueTimestamp` and `PolyGlueDuration`. They hold exact values and never depend on the device time zone.

🅾️ **Objective-C · Make a Date, a Moment and a Wait**

```objc
PolyGlueDate *day = [PolyGlueDate dateWithYear:2024 month:2 day:29];
PolyGlueTimestamp *now = [PolyGlueTimestamp timestampWithDate:[NSDate date]];
PolyGlueDuration *wait = [PolyGlueDuration durationWithTimeInterval:1.5];
```

- `PolyGlueDate` has `year`, `month`, `day` and `daysSinceEpoch`, and converts to and from `NSDateComponents`. A day that does not exist, such as 2023-02-29, gives `nil`.
- `PolyGlueTimestamp` counts microseconds since 1970-01-01T00:00:00Z. Converting an `NSDate` rounds down, so an instant before 1970 stays exact.
- `PolyGlueDuration` counts signed nanoseconds. `timeInterval` gives seconds as a `double`.

A date outside 0001-01-01 to 9999-12-31 that comes from another language fails the call with `PolyGlueStatusInvalidDescriptor`.

### 📌 Constants

Public constants use the prefix and PascalCase, such as `DemoLowest` for `LOWEST`, and Swift sees them in camelCase, such as `lowest`. Scalars, enums and flags are `static const` values in `constants.h`, with exact integer limits and float bits, including `-0`. Strings, `bytes`, lists, arrays and optionals are immutable objects created once when the library loads: `bytes` is an `NSData`, and an optional is a nullable object, such as an `NSNumber`, that is `nil` when the IDL sets it to `null`.

📄 **IDL · Describe the Lowest Number, a Favorite Shelf and a Greeting**

```idl
const LOWEST: int64 = -9223372036854775808;
const FAVORITE: Shelf = Shelf.Back;
const GREETING: string = "Café";
const SHELVES: list<Shelf> = [Shelf.Back, Shelf.Front];
```

🅾️ **Objective-C · Read the Generated Constants**

```objc
static const int64_t DemoLowest NS_SWIFT_NAME(lowest) = INT64_MIN;
static const DemoShelf DemoFavorite NS_SWIFT_NAME(favorite) = DemoShelfBack;
FOUNDATION_EXPORT NSString *const DemoGreeting NS_SWIFT_NAME(greeting);
FOUNDATION_EXPORT NSArray<NSNumber *> *const DemoShelves NS_SWIFT_NAME(shelves);
```

### ⏳ Async Operations

An `async` operation takes a completion block as its last argument. The block receives the result or an `NSError`, exactly once, on a global queue, so dispatch to the main queue for UI work. Swift imports these methods as `async` functions.

📄 **IDL · Describe a Bakery That Counts and Finds Later**

```idl
interface Bakery +cpp {
    async count(order: Order): int32;
    async find(name: string): optional<string>;
    async reset(): void;
}
```

🅾️ **Objective-C · Count an Order With a Completion Block**

```objc
[bakery count:order completion:^(int32_t result, NSError *error) {
    // error is nil on success.
}];
[bakery find:@"key" completion:^(NSString *result, NSError *error) {
    // An absent optional result is nil with a nil error.
}];
```

🍎 **Swift · Count an Order With Await in Swift**

```swift
let count = try await bakery.count(order)
```

A `static async` operation of a C++ interface is a class method with the same completion block, so you call it without an instance.

📄 **IDL · Describe a Timeline That Schedules Later**

```idl
interface Timeline +cpp {
    static async schedule(title: string, minutes: int32): string;
}
```

🅾️ **Objective-C · Schedule an Entry With a Completion Block**

```objc
[TimelineTimeline schedule:@"review" minutes:15 completion:^(NSString *result, NSError *error) {
    // error is nil on success.
}];
```

A static operation can return an interface with async operations that Objective-C only calls. `create` returns a new C++ object, and `shared` returns the one object the C++ code keeps.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🅾️ **Objective-C · Fetch a Page With the Shared Client**

```objc
NSError *error = nil;
CalcHttpClient *client = [CalcHttpClient sharedWithError:&error];
[client fetch:@"https://example.com" completion:^(CalcHttpResponse *response, NSError *fetchError) {
    // fetchError is nil on success.
}];
```

[downloads-check.m](../../examples/apple/objc/downloads/downloads-check.m) checks `create` and `shared` on the C++ downloader.

An Objective-C class that implements an async operation receives the same completion block and calls it once, from any thread. An error from `PolyGlueObjcErrorDomain` keeps its code, `PolyGlueStatusCancelled` included, and any other error becomes `PolyGlueStatusProviderFailed`. The codes `PolyGlueStatusNotReady` and `PolyGlueStatusDrainPending` describe a wait, so they become `PolyGlueStatusProviderFailed` too. The caller also receives the `localizedDescription` of the error, or the reason of an exception the method raised. When the caller cancels, your method keeps running and its late answer is ignored. To stop early, declare a [`CancellationToken`](#-cancellation) parameter and read it. If the implementation releases the block without calling it, the caller gets `PolyGlueStatusProviderFailed`. The full example is [tasks-check.m](../../examples/apple/objc/tasks/tasks-check.m), with the Swift side in [ImportedTasksCheck.swift](../../examples/apple/objc/tasks/ImportedTasksCheck.swift).

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them. [timeline-check.m](../../examples/apple/objc/timeline/timeline-check.m) checks both directions.

📄 **IDL · Describe a Timeline and a Retoucher That Pass Hosts**

```idl
record Pass {
    host: Host;
    seat: int32;
}

interface Timeline +cpp {
    async seat(passes: list<Pass>): optional<Pass>;
}

interface Retoucher +objc {
    async greet(hosts: list<Host>): optional<Host>;
}
```

🅾️ **Objective-C · Seat Two Hosts**

```objc
TimelineHost *ana = [timeline invite:@"Ana" error:&error];
TimelineHost *rui = [timeline invite:@"Rui" error:&error];
NSArray<TimelinePass *> *passes = @[[[TimelinePass alloc] initWithHost:ana seat:1], [[TimelinePass alloc] initWithHost:rui seat:2]];
[timeline seat:passes completion:^(TimelinePass *_Nullable pass, NSError *_Nullable seatError) {
    // pass is the last pass, or nil when seatError is set.
}];
```

🅾️ **Objective-C · Greet the Last Host**

```objc
- (void)greet:(NSArray<TimelineHost *> *)hosts completion:(void (^)(TimelineHost *_Nullable result, NSError *_Nullable error))completion {
    completion(hosts.lastObject, nil);
}
```

### 📞 Callbacks

A callback is a block type named after the callback. Like a generated method, the block returns `NO`, or `nil` for an object result, and sets the error when it fails, and a scalar result is written through a pointer.

📄 **IDL · Describe a Bakery That Reports Progress**

```idl
callback Progress(done: int32, total: int32): void;

interface Bakery +cpp {
    progress(steps: int32, report: Progress): int32;
    keep(@ownership("retained") report: Progress): void;
}
```

🅾️ **Objective-C · Bake While Logging the Progress**

```objc
int32_t steps = 0;
[bakery progress:3 report:^BOOL(int32_t done, int32_t total, NSError **error) {
    NSLog(@"%d of %d", done, total);
    return YES;
} result:&steps error:&error];
```

C++ may call a plain callback only during the call, a `@ownership("one-shot")` callback once during the call and a `@ownership("retained")` callback for as long as it keeps it. An Objective-C implementation receives C++ callbacks as the same block type. A plain or one-shot block it keeps fails with an error after the call ends.

#### 🧾 Interfaces in Callbacks

A callback takes and returns interface references. A block may keep a reference it receives after the call. This code comes from [examples/apple/objc/tasks](../../examples/apple/objc/tasks).

📄 **IDL · Describe Callbacks That Pass Receipts**

```idl
callback Inspect(receipt: Receipt): string;

callback Issue(name: string): Receipt;

interface Bakery {
    inspect(inspect: Inspect): string;
    issued(issue: Issue): string;
}
```

🅾️ **Objective-C · Inspect a Receipt**

```objc
NSString *label = [bakery inspect:^NSString *(TasksReceipt *receipt, NSError **failure) {
  return [receipt labelWithError:failure];
}
                            error:&error];
```

🅾️ **Objective-C · Read the Receipt a C++ Lambda Returns**

```objc
- (nullable NSString *)label:(TasksIssue)issue error:(NSError *_Nullable *_Nullable)error {
    TasksReceipt *receipt = issue(@"wheat", error);
    return receipt == nil ? nil : [receipt labelWithError:error];
}
```

#### ↩️ Returned Callbacks

An operation can return a callback. The caller owns the block, so it may keep it and call it later. This code comes from [examples/apple/objc/tasks](../../examples/apple/objc/tasks).

📄 **IDL · Describe a Taster That Returns a Step**

```idl
callback Step(index: int32): int32;

interface Taster {
    stepper(factor: int32): Step;
}
```

🅾️ **Objective-C · Return a Step Block**

```objc
- (nullable TasksStep)stepper:(int32_t)factor error:(NSError *_Nullable *_Nullable)error {
    return ^BOOL(int32_t index, int32_t *result, NSError **failure) {
      *result = index * factor;
      return YES;
    };
}
```

🅾️ **Objective-C · Call the Returned Step Later**

```objc
TasksStep times = [bakery multiplier:4 error:&error];
int32_t multiplied = 0;
BOOL called = times(5, &multiplied, &error);
```

#### ❔ Optional Callbacks

A synchronous operation can take an optional callback as a nullable block. Pass `nil` for no block. A present block has the lifetime of its parameter. This code comes from [examples/apple/objc/tasks](../../examples/apple/objc/tasks).

📄 **IDL · Describe a Taster That Takes an Optional Step**

```idl
interface Taster {
    retaste(count: int32, step: optional<Step>): int32;
}
```

🅾️ **Objective-C · Sum an Optional Step Block**

```objc
- (BOOL)retaste:(int32_t)count step:(nullable TasksStep)step result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    if (step == nil) {
        *result = -1;
        return YES;
    }

    int32_t total = 0;

    for (int32_t index = 1; index <= count; ++index) {
        int32_t value = 0;

        if (!step(index, &value, error)) {
            return NO;
        }

        total += value;
    }

    *result = total;
    return YES;
}
```

🅾️ **Objective-C · Pass No Block, Then One**

```objc
int32_t maybe = 0;
[bakery maybe:3 step:nil result:&maybe error:&error];
TasksStep tens = ^BOOL(int32_t index, int32_t *value, NSError **failure) {
  (void)failure;
  *value = index * 10;
  return YES;
};
[bakery maybe:3 step:tens result:&maybe error:&error];
```

#### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Transform(text: string): string;
callback Step(index: int32): int32;
callback Survey(count: int32, step: Step): int32;
callback Brand(prefix: string): Transform;

interface Taster {
    survey(count: int32, survey: Survey): int32;
    brand(brand: Brand): string;
}
```

🅾️ **Objective-C · Hand the Survey a Step Block**

```objc
- (BOOL)survey:(int32_t)count survey:(TasksSurvey)survey result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    TasksStep tens = ^BOOL(int32_t index, int32_t *value, NSError **failure) {
      (void)failure;
      *value = index * 10;
      return YES;
    };
    return survey(count, tens, result, error);
}

- (nullable NSString *)brand:(TasksBrand)brand error:(NSError *_Nullable *_Nullable)error {
    TasksTransform transform = brand(@"<", error);

    if (transform == nil) {
        return nil;
    }

    return transform(@"x", error);
}
```

🅾️ **Objective-C · Pass a Survey and a Brand**

```objc
TasksSurvey sum = ^BOOL(int32_t count, TasksStep step, int32_t *value, NSError **failure) {
  int32_t total = 0;

  for (int32_t index = 1; index <= count; ++index) {
      int32_t stepped = 0;

      if (!step(index, &stepped, failure)) {
          return NO;
      }

      total += stepped;
  }

  *value = total;
  return YES;
};
int32_t surveyed = 0;
[bakery survey:3 survey:sum result:&surveyed error:&error];
TasksBrand brand = ^TasksTransform _Nullable(NSString *prefix, NSError **failure) {
  (void)failure;
  return ^NSString *_Nullable(NSString *text, NSError **inner) {
    (void)inner;
    return [prefix stringByAppendingString:text];
  };
};
NSString *branded = [bakery brand:brand error:&error];
```

#### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe a Tray That Holds Transform Callbacks**

```idl
callback Transform(text: string): string;

record Tray {
    name: string;
    transform: Transform;
    spare: optional<Transform>;
}

interface Taster {
    tray(prefix: string): Tray;
    load(tray: Tray): string;
    reload(text: string): string;
    transforms(prefixes: list<string>): list<Transform>;
    attempt(prefix: string): Result<Transform, Spoil>;
}
```

🅾️ **Objective-C · Return and Keep Transform Blocks Inside Values**

```objc
static TasksTransform prefixed(NSString *prefix) {
    return ^NSString *_Nullable(NSString *text, NSError **failure) {
      return [prefix stringByAppendingString:text];
    };
}

- (nullable TasksTray *)tray:(NSString *)prefix error:(NSError *_Nullable *_Nullable)error {
    TasksTransform spare = ^NSString *_Nullable(NSString *text, NSError **failure) {
      return [text stringByAppendingString:@"?"];
    };
    return [[TasksTray alloc] initWithName:@"objc" transform:prefixed(prefix) spare:spare];
}

- (nullable NSString *)load:(TasksTray *)tray error:(NSError *_Nullable *_Nullable)error {
    self.loaded = tray;
    return tray.transform(@"w", error);
}

- (nullable TasksTransformSpoilResult *)attempt:(NSString *)prefix error:(NSError *_Nullable *_Nullable)error {
    return prefix.length > 0 ? [TasksTransformSpoilResult successWithValue:prefixed(prefix)] : [TasksTransformSpoilResult failureWithError:TasksSpoilBurnt];
}
```

🅾️ **Objective-C · Pass a Tray and Call the Callbacks a Value Holds**

```objc
TasksTransform shout = ^NSString *_Nullable(NSString *text, NSError **failure) {
  return [text stringByAppendingString:@"!"];
};
NSString *loaded = [bakery load:[[TasksTray alloc] initWithName:@"objc" transform:shout spare:nil] error:&error];
TasksTray *tray = [bakery tray:@"#" error:&error];
NSString *named = tray.transform(@"x", &error);
NSArray<TasksTransform> *transforms = [bakery transforms:@[ @"a", @"b" ] error:&error];
TasksTransformSpoilResult *attempted = [bakery attempt:@"t" error:&error];
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Glaze and a Board of Transforms**

```idl
variant Glaze {
    Plain: string;
    Brushed: Transform;
}

interface Taster {
    glazeOf(prefix: string): Glaze;
    boards(prefixes: list<string>): map<string, Transform>;
}
```

🅾️ **Objective-C · Return Transforms in a Variant and a Map**

```objc
- (nullable TasksGlaze *)glazeOf:(NSString *)prefix error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [TasksGlaze brushed:prefixed(prefix)];
}

- (nullable NSDictionary<NSString *, TasksTransform> *)boards:(NSArray<NSString *> *)prefixes error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSMutableDictionary<NSString *, TasksTransform> *boards = [NSMutableDictionary dictionary];

    for (NSString *prefix in prefixes) {
        boards[prefix] = prefixed(prefix);
    }

    return boards;
}
```

🅾️ **Objective-C · Call the Transforms a Variant and a Map Hold**

```objc
TasksGlaze *glazeOf = [bakery glazeOf:@"#" error:&error];
NSString *brushed = glazeOf.tag == TasksGlazeTagBrushed ? glazeOf.brushed(@"x", &error) : @"";
NSDictionary<NSString *, TasksTransform> *boards = [bakery boards:@[ @"m", @"n" ] error:&error];
NSString *boarded = boards[@"m"](@"x", &error);
```

#### 🔁 Callbacks in Async Operations

An async operation takes blocks too. The operation keeps a plain block until the implementation finishes the operation, so the implementation may call it from another queue meanwhile, and a call after that fails with `PolyGlueStatusStaleHandle`. A one-shot callback works once until the operation completes. An async operation also takes optional callbacks and completes with a callback that the caller owns.

📄 **IDL · Describe a Proof That Reports Each Step**

```idl
callback Step(index: int32): int32;

interface Bakery +cpp {
    async proof(count: int32, step: Step): int32;
}

interface Batcher +objc {
    async knead(count: int32, step: Step): int32;
}
```

🅾️ **Objective-C · Proof While Answering Each Step**

```objc
[bakery proof:3
         step:^BOOL(int32_t index, int32_t *result, NSError **error) {
           *result = index * index;
           return YES;
         }
    completion:^(int32_t total, NSError *error) {
      NSLog(@"%d", total);
    }];
```

🅾️ **Objective-C · Call the Step From a Global Queue**

```objc
- (void)knead:(int32_t)count step:(TasksStep)step completion:(void (^)(int32_t, NSError *_Nullable))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      int32_t total = 0;

      for (int32_t index = 1; index <= count; ++index) {
          int32_t value = 0;
          NSError *error = nil;

          if (!step(index, &value, &error)) {
              completion(0, error);
              return;
          }

          total += value;
      }

      completion(total, nil);
    });
}
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface Batcher +objc {
    async pacing(factor: int32): Step;
}
```

🅾️ **Objective-C · Keep the Step Block**

```objc
[bakery pacing:2
    completion:^(TasksStep result, NSError *failure) {
      paced = result;
      dispatch_semaphore_signal(done);
    }];
```

🅾️ **Objective-C · Complete With a Step Block**

```objc
- (void)pacing:(int32_t)factor completion:(void (^)(TasksStep _Nullable, NSError *_Nullable))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      completion(
          ^BOOL(int32_t index, int32_t *result, NSError **failure) {
            (void)failure;
            *result = index * factor;
            return YES;
          },
          nil);
    });
}
```

### 🌊 Streams

A `Stream<T>` from C++ is a `PolyGlueObjcStream`, read once and one item at a time. `nextWithCompletion:` asks the producer for one item and calls the block once on a global queue: with the item, with `nil` when the stream ended, or with an error when it failed, whose `localizedDescription` is the message the producer gave. Ask for the next item from inside the block. Scalar, enum and flags items are `NSNumber`, and an absent optional item is `NSNull`.

📄 **IDL · Describe a Bakery That Sends Its Loaves**

```idl
interface Bakery +cpp {
    loaves(count: int32): Stream<Order>;
    async batch(count: int32): Stream<string>;
}
```

🅾️ **Objective-C · Read Every Loaf**

```objc
static void readLoaves(PolyGlueObjcStream<TasksOrder *> *loaves) {
    [loaves nextWithCompletion:^(TasksOrder *loaf, NSError *error) {
        if (loaf != nil) {
            NSLog(@"%@", loaf.name);
            readLoaves(loaves);
        }
    }];
}

readLoaves([bakery loaves:3 error:&error]);
```

`cancel` stops reading early. It tells the producer to stop, and a waiting block and every later read receive a `Cancelled` error. Releasing an unread stream also stops its producer. An async operation passes the stream to its completion block.

🍎 **Swift · Read Every Loaf**

```swift
let loaves = try bakery.loaves(3)

while let loaf = try await loaves.next() {
    print(loaf.name)
}
```

Swift imports `nextWithCompletion:` as `next() async throws`, which returns `nil` at the end. The `tasks` example checks every case in the `objective-c.yml` workflow: a whole stream, a failed one, early cancellation, interface items, optional items, optional interface items and an async result.

An implementation returns a stream it builds with `streamWithProducer:`. PolyGlue runs the producer block once for each item the reader needs. The block calls `deliver` once, from any thread, and a second call does nothing: with the item, with `nil` to end the stream, or with an error to fail it. An error in `PolyGlueObjcErrorDomain` ends the stream with its status, and any other error ends it with `ProviderFailed`. Either way the reader receives the error's `localizedDescription`. A block that releases `deliver` without calling it ends the stream with `ProviderFailed`. When the reader cancels, PolyGlue also cancels your stream, even while it waits for an item, and the block is not called again.

📄 **IDL · Describe an Oven That Objective-C Implements**

```idl
interface Oven +objc {
    rolls(count: int32): Stream<int64>;
}
```

🅾️ **Objective-C · Send the Rolls**

```objc
- (nullable PolyGlueObjcStream<NSNumber *> *)rolls:(int32_t)count error:(NSError **)error {
    __block int64_t next = 1;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSNumber *, NSError *)) {
        deliver(next <= count ? @(next++) : nil, nil);
    }];
}
```

An item can also hold interfaces and `PolyGlueObjcData` buffers, directly or inside a record, an optional, a list, a map, a `Result` or a variant, in both directions. Each item holds its own references.

📄 **IDL · Stream Proofs Through C++**

```idl
interface Retoucher +objc {
    proofs(): Stream<Proof>;
}

interface Timeline +cpp {
    relayProofs(retoucher: Retoucher): Stream<Proof>;
}
```

🅾️ **Objective-C · Send New Proofs**

```objc
- (nullable PolyGlueObjcStream<TimelineProof *> *)proofsWithError:(NSError **)error {
    NSArray<PolyGlueObjcData *> *photos = @[[PolyGlueObjcData dataWithLength:2 error:error]];
    __block NSUInteger index = 0;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(TimelineProof *, NSError *)) {
        TimelineProof *proof = index < photos.count ? [[TimelineProof alloc] initWithPhoto:photos[index] caption:@"proof"] : nil;
        index += 1;
        deliver(proof, nil);
    }];
}
```

🅾️ **Objective-C · Read the Proofs C++ Relays**

```objc
PolyGlueObjcStream<TimelineProof *> *relayed = [timeline relayProofs:retoucher error:&error];
[relayed nextWithCompletion:^(TimelineProof *proof, NSError *nextError) {
    NSLog(@"%@", proof.caption);
}];
```

An async operation passes the stream to its completion block, which can run later on any queue. The `Batcher` of the `tasks` example completes on a global queue, and C++ reads the batches through the service slot.

📄 **IDL · Describe a Batcher That Completes With a Stream**

```idl
interface Batcher +objc {
    async batches(count: int32): Stream<int64>;
}
```

🅾️ **Objective-C · Complete With the Batches**

```objc
- (void)batches:(int32_t)count completion:(void (^)(PolyGlueObjcStream<NSNumber *> *, NSError *))completion {
    __block int64_t next = 1;

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion([PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSNumber *, NSError *)) {
            const int64_t batch = next++;
            deliver(batch <= count ? @(batch * 100) : nil, nil);
        }], nil);
    });
}
```

### 🔌 Interfaces

An interface without markers, or one marked `+objc`, becomes a protocol that you implement, plus a service class that sets and gets it. An interface Objective-C does not implement becomes a class you call, as in [Create and call C++ objects](#-create-and-call-c-objects).

📄 **IDL · Describe a Store With Settings and Availabilities**

```idl
interface Store {
    echo(input: Settings): Settings;
    availability(input: Availability): Availability;
    reset(): void;
}
```

🅾️ **Objective-C · Read the Generated Store Protocol**

```objc
@protocol DemoStore <NSObject>
- (nullable DemoSettings *)echo:(DemoSettings *)input error:(NSError * _Nullable * _Nullable)error;
- (BOOL)availability:(DemoAvailability)input result:(DemoAvailability *)result error:(NSError * _Nullable * _Nullable)error;
- (BOOL)resetWithError:(NSError * _Nullable * _Nullable)error;
@end
```

Required object results come back directly, while scalars, enums, flags and optionals use a `result` pointer with a `BOOL` return. Operation names that start an ARC method family, such as `copy`, `copyData`, `new`, `alloc`, `init` or `mutableCopy`, fail generation with `OBJC_NAME_COLLISION`.

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueObjcWeakRef<T>`, and `lockWithError:` returns the implementation while some owner still holds it, or `nil` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value or a `Result` value of a synchronous operation. This code comes from [examples/apple/objc/timeline](../../examples/apple/objc/timeline).

📄 **IDL · Remember a Host Weakly**

```idl
record Watch {
    name: string;
    target: WeakRef<Host>;
    backup: optional<WeakRef<Host>>;
}

interface Timeline +cpp {
    static create(): Timeline;
    invite(name: string): Host;
    remember(host: WeakRef<Host>): void;
    recall(): WeakRef<Host>;
}

interface Retoucher +objc {
    pickWatched(watch: Watch): WeakRef<Host>;
}
```

🟦 **C++ · Keep a Weak Host**

```cpp
void CppTimeline::remember(polyglue::WeakRef<Host> host) {
    storedRemembered = std::move(host);
}

polyglue::WeakRef<Host> CppTimeline::recall() {
    return storedRemembered;
}
```

🅾️ **Objective-C · Hand C++ a Weak Host**

```objc
TimelineHost *ana = [timeline invite:@"Ana" error:&error];
PolyGlueObjcWeakRef<TimelineHost *> *weak = [[PolyGlueObjcWeakRef alloc] initWeakening:ana error:&error];
[timeline remember:weak error:&error];
TimelineHost *host = [[timeline recallWithError:&error] lockWithError:&error];
```

🅾️ **Objective-C · Return a Weak Host From an Implementation**

```objc
- (nullable PolyGlueObjcWeakRef<TimelineHost *> *)pickWatched:(TimelineWatch *)watch error:(NSError *_Nullable *_Nullable)error {
    return watch.backup != nil ? watch.backup : watch.target;
}
```

You can weaken a reference that another language implements, such as the host C++ returned. Weakening an Objective-C implementation fails with `PolyGlueStatusInvalidArgument`, because it has no native owner to weaken.

Arrays, dictionaries and results hold weak references too, and each one stays weak. A result class is named after the interface, such as `TimelineHostWeakStringResult`.

📄 **IDL · Line Up Hosts Weakly**

```idl
interface Retoucher +objc {
    line(hosts: list<WeakRef<Host>>): list<WeakRef<Host>>;
    first(hosts: list<WeakRef<Host>>): Result<WeakRef<Host>, string>;
}

interface Timeline +cpp {
    occupant(named: map<string, WeakRef<Host>>, name: string): Result<WeakRef<Host>, string>;
}
```

🅾️ **Objective-C · Find the Host of a Name**

```objc
TimelineHostWeakStringResult *occupant = [timeline occupant:@{@"attic": weak} name:@"attic" error:&error];

if (occupant.isSuccess) {
    TimelineHost *host = [occupant.value lockWithError:&error];
}
```

🅾️ **Objective-C · Receive and Return Arrays and Results of Weak Hosts**

```objc
- (nullable NSArray<PolyGlueObjcWeakRef<TimelineHost *> *> *)line:(NSArray<PolyGlueObjcWeakRef<TimelineHost *> *> *)hosts error:(NSError *_Nullable *_Nullable)error {
    return hosts.reverseObjectEnumerator.allObjects;
}

- (nullable TimelineHostWeakStringResult *)first:(NSArray<PolyGlueObjcWeakRef<TimelineHost *> *> *)hosts error:(NSError *_Nullable *_Nullable)error {
    return hosts.count > 0 ? [TimelineHostWeakStringResult successWithValue:hosts.firstObject] : [TimelineHostWeakStringResult failureWithError:@"nobody"];
}
```

A record field holds lists, maps and results of weak references the same way.

📄 **IDL · Group Hosts Weakly in a Record**

```idl
record Crowd {
    members: list<WeakRef<Host>>;
    rooms: map<string, WeakRef<Host>>;
    lead: Result<WeakRef<Host>, string>;
}
```

🅾️ **Objective-C · Regroup a Crowd**

```objc
TimelineCrowd *crowd = [[TimelineCrowd alloc] initWithMembers:@[weak, other] rooms:@{@"attic": weak} lead:[TimelineHostWeakStringResult successWithValue:other]];
TimelineCrowd *regrouped = [timeline regroup:crowd error:&error];
TimelineHost *first = [regrouped.members.firstObject lockWithError:&error];
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Hosts**

```idl
interface Timeline +cpp {
    async noticeLater(host: WeakRef<Host>): WeakRef<Host>;
    async regroupLater(lead: WeakRef<Host>, crowd: Crowd): Crowd;
}

interface Retoucher +objc {
    async regroupLater(lead: WeakRef<Host>, crowd: Crowd): Crowd;
}
```

🅾️ **Objective-C · Regroup a Crowd Later**

```objc
- (void)regroupLater:(PolyGlueObjcWeakRef<TimelineHost *> *)lead crowd:(TimelineCrowd *)crowd completion:(void (^)(TimelineCrowd *_Nullable result, NSError *_Nullable error))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion([[TimelineCrowd alloc] initWithMembers:crowd.members.reverseObjectEnumerator.allObjects rooms:crowd.rooms lead:[TimelineHostWeakStringResult successWithValue:lead]], nil);
    });
}
```

🅾️ **Objective-C · Await Weak Hosts**

```objc
[timeline noticeLater:weak completion:^(PolyGlueObjcWeakRef<TimelineHost *> *_Nullable noticed, NSError *_Nullable error) {
    NSLog(@"%@", [[noticed lockWithError:nil] nameWithError:nil]);
}];
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Hosts**

```idl
interface Timeline +cpp {
    members(crowd: Crowd): Stream<WeakRef<Host>>;
}

interface Retoucher +objc {
    members(crowd: Crowd): Stream<WeakRef<Host>>;
}
```

🅾️ **Objective-C · Stream the Members**

```objc
- (nullable PolyGlueObjcStream<PolyGlueObjcWeakRef<TimelineHost *> *> *)members:(TimelineCrowd *)crowd error:(NSError *_Nullable *_Nullable)error {
    __block NSUInteger index = 0;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(PolyGlueObjcWeakRef<TimelineHost *> *_Nullable, NSError *_Nullable)) {
      deliver(index < crowd.members.count ? crowd.members[index++] : nil, nil);
    }];
}
```

🅾️ **Objective-C · Read Weak Hosts**

```objc
PolyGlueObjcStream<PolyGlueObjcWeakRef<TimelineHost *> *> *members = [timeline members:crowd error:&error];
[members nextWithCompletion:^(PolyGlueObjcWeakRef<TimelineHost *> *_Nullable member, NSError *_Nullable nextError) {
    NSLog(@"%@", [[member lockWithError:nil] nameWithError:nil]);
}];
```

### 🧬 Inheritance

A derived interface's protocol inherits its base protocol, so your object conforms to both. A class C++ implements subclasses its base class when the base is a class too.

📄 **IDL · Describe a Dog That Is Also an Animal**

```idl
interface Animal { legs(): int32; }
interface Dog : Animal { bark(times: int32): string; }
interface Shape +cpp { area(): float64; }
interface Square : Shape +cpp { side(): float64; }
```

🅾️ **Objective-C · Treat an Animal as a Dog Again**

```objc
// An object that implements Dog reaches C++ as an Animal and keeps its Dog view.
id<ZooDog> dog = [ZooDogService cast:animal error:&error];
ZooSquare *square = [ZooSquare cast:shape error:&error];
```

`cast` returns the same implementation, with no second provider, or `nil` when the implementation does not provide the derived interface. It fills the error only when the check itself fails. An object you pass where a base is expected lends its most derived interface, so C++ can cast it back. An interface Objective-C implements cannot inherit an interface Objective-C only calls. The full example is [zoo-check.m](../../examples/apple/objc/zoo/zoo-check.m), and Swift uses it in [ImportedZooCheck.swift](../../examples/apple/objc/zoo/ImportedZooCheck.swift).

The base can also come from a module you import, such as a kitchen `TareScale` that inherits the pantry `Scale`, or a kitchen `OvenTimer` class that subclasses the pantry `Timer` class. An object passed or stored as a pantry scale still lends its tare scale. Link the sources of the module that declares the derived interface, because the base module finds that interface's service class by name, and a missing one fails the call. This code comes from [modules-check.m](../../examples/apple/objc/modules/modules-check.m).

🅾️ **Objective-C · Read the Tare Scale Stored as the Pantry Scale**

```objc
[PantryScaleService set:[[ObjcTareScale alloc] init] error:&error];
id<KitchenTareScale> tareScale = [KitchenTareScaleService cast:[PantryScaleService getWithError:&error] error:&error];
```

#### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous.

📄 **IDL · Describe a Night Feeder That Is Also a Feeder**

```idl
interface Feeder +cpp +objc {
    async feed(grams: int32): int32;
}

interface NightFeeder : Feeder +cpp +objc {
    async lamp(): string;
    shift(): int32;
}
```

🅾️ **Objective-C · Implement a Night Feeder**

```objc
@implementation ObjcNightFeeder

- (void)feed:(int32_t)grams completion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    completion(grams * 3, nil);
}

- (void)lampWithCompletion:(void (^)(NSString *_Nullable result, NSError *_Nullable error))completion {
    completion(@"lit", nil);
}

- (BOOL)shiftWithResult:(int32_t *)result error:(NSError **)error {
    *result = 2;
    return YES;
}

@end
```

🅾️ **Objective-C · Store a Night Feeder as the Feeder and Cast It Back**

```objc
[ZooFeederService set:[[ObjcNightFeeder alloc] init] error:&error];
id<ZooFeeder> feeder = [ZooFeederService getWithError:&error];
id<ZooNightFeeder> nightFeeder = [ZooNightFeederService cast:feeder error:&error];
[nightFeeder lampWithCompletion:^(NSString *lamp, NSError *lampError) {
    NSLog(@"%@", lamp);
}];
```

C++ casts an Objective-C night feeder passed as a feeder down to a night feeder. [zoo-check.m](../../examples/apple/objc/zoo/zoo-check.m) also checks a C++ night feeder and an `Aviary` that inherits the synchronous `Resident`.

### 🧪 Generic Records

Objective-C has no generic classes, so each concrete instance is its own class named after its C name, such as `PagesPageUser` for `Page<User>` and `PagesPairUserEnumStatus` for `Pair<User, Status>`. See [pages-check.m](../../examples/apple/objc/pages/pages-check.m).

### 🛑 Cancellation

A `CancellationToken` parameter is a `PolyGlueObjcCancellationToken`. A `PolyGlueObjcCancellationSource` owns the right to cancel, and the token only observes it. An implementation receives its own token and reads `cancelled`. A token that is already cancelled stops a call before it reaches the implementation, with `PolyGlueStatusCancelled`.

🅾️ **Objective-C · Cancel a Download With a Cancellation Source**

```objc
PolyGlueObjcCancellationSource *source = [[PolyGlueObjcCancellationSource alloc] initWithError:&error];
[downloader download:0 cancellation:source.token completion:^(int32_t result, NSError *error) { /* error.code is PolyGlueStatusCancelled */ }];
[source cancel];
```

A completion block has no cancel method, so every async method of a class you call also has a `start` method that returns a `PolyGlueObjcAsyncCall`. Cancelling the call affects only that operation, and the completion still runs exactly once.

🅾️ **Objective-C · Cancel a Started Call Directly**

```objc
PolyGlueObjcAsyncCall *call = [downloader startHoldWithCompletion:^(int32_t result, NSError *error) { /* error.code is PolyGlueStatusCancelled */ }];
[call cancel];
```

Swift imports these as `ObjcCancellationSource`, `ObjcCancellationToken` and `ObjcAsyncCall`. A protocol you implement has no `start` method, because calling your own object needs no cancellation. See [downloads-check.m](../../examples/apple/objc/downloads/downloads-check.m).

### 📥 Modules That Import Other Modules

A module can use the records, enums, flags and interfaces of a module it depends on. Set `targets.objc.include_prefix` in the dependency. Each module keeps its own prefix and Clang module, and the importing module's headers import the dependency's module.

📄 **YAML · Name the Pantry Module**

```yaml
targets:
  objc:
    module: Pantry
    prefix: Pantry
    include_prefix: app/pantry
```

Compile each module's `objc` folder on its own, and give the importing module the dependency's `objc` folder and its `include` folder. The full example is [modules-check.m](../../examples/apple/objc/modules/modules-check.m), and Swift imports both modules in [ImportedModulesCheck.swift](../../examples/apple/objc/modules/ImportedModulesCheck.swift).

### ✏️ Names

The `@c.name` annotation changes the shared C ABI name of a declaration, while Objective-C names come from `targets.objc.module` and `targets.objc.prefix`.

📄 **IDL · Describe Storage With a Custom C Name**

```idl
@c.name("demo_storage")
interface Storage {
    clear(): void;
}
```

🅾️ **Objective-C · Get the Storage and Clear It**

```objc
id<DemoStorage> storage = [DemoStorageService getWithError:&error];
[storage clearWithError:&error];
```

The Objective-C name stays `DemoStorage`, and `@cpp.name` changes only C++ names. Every target shares the C ABI, so generate all of them from the same IDL.

`@objc.name` renames an Objective-C method. Objective-C has no overloads, so every overload of an operation needs its own `@objc.name`, and generation fails with `NATIVE_UNSUPPORTED` when one is missing. When a derived interface overloads an operation it inherits, the new operation needs its own `@objc.name`, and the inherited one keeps its name. Two methods that would end with the same selector fail with `OBJC_NAME_COLLISION`. `@objc.selector("tickWithCount:error:")` sets every keyword of a method's selector, including the result, error and completion keywords, and a wrong keyword count fails with `OBJC_SELECTOR`.

📄 **IDL · Describe a Ledger With Two Ways to Find**

```idl
interface Ledger +cpp {
    @objc.name("findByNumber")
    find(number: int64): string;
    @objc.name("findByName")
    find(name: string): int64;
}
```

🅾️ **Objective-C · Find an Entry by Number and by Name**

```objc
NSString *label = [ledger findByNumber:12 error:&error];
int64_t length = 0;
[ledger findByName:@"four" result:&length error:&error];
```

C++ keeps both overloads as `find`. A type can use a name such as `Error`, `FieldValue` or `PolyGlueValue`. Only names that would be ambiguous for Swift's importer fail with `OBJC_NAME_COLLISION`: Swift keywords such as `Self`, `Swift`, `Foundation`, `ObjectiveC`, `NSObject`, `ObjcStatus`, `ServiceObservation` when the module has a service, and `ObjcDate`, `ObjcTimestamp` and `ObjcDuration` when it uses dates or times. A member also fails when Objective-C cannot declare it: a field named like an `NSObject` method such as `hash`, `retain` or `self`, a field, operation or parameter named like a macro such as `nil` or `YES`, and an operation named `subscript` when Swift names are enabled. Give it another name with `@objc.name`.

### 🍏 Apple Availability

`@platform.apple` sets the minimum Apple system versions of a type or an operation:

📄 **IDL · Describe a Camera Available on Newer Systems**

```idl
interface Camera +objc {
    @platform.apple(ios: "99.0", macos: "99.0")
    capture(frame: Frame): Frame;

    size(): int32;
}
```

🅾️ **Objective-C · Implement the Camera**

```objc
@implementation ObjcCamera

- (nullable OpticsFrame *)capture:(OpticsFrame *)frame error:(NSError **)error API_AVAILABLE(ios(99.0), macos(99.0)) {
    return frame;
}

- (BOOL)sizeWithResult:(int32_t *)result error:(NSError **)error {
    *result = 3;
    return YES;
}

@end
```

The generated protocol declares `capture:error:` with `API_AVAILABLE(ios(99.0), macos(99.0))`. A declaration is never more widely available than what it uses: a record needs the types of its fields, an interface needs its base, and an operation needs its interface and the types of its arguments and result. A platform it omits takes the needed version, and a lower version fails. When another language calls an Objective-C implementation of an operation that needs a newer system than the one running, the call fails with `UNAVAILABLE_PLATFORM` before your Objective-C code runs. [examples/apple/availability](../../examples/apple/availability) proves this with a C++ caller.

## 🧱 Buffers

A `DataView` parameter is `NSData *`, and native code reads its bytes in place for the call. A `MutableDataView` parameter is `NSMutableData *`, and native code writes into its bytes in place. A `DataRef` is a `PolyGlueObjcData *` (`ObjcData` in Swift), which owns shared native bytes, so passing it or keeping it never copies them.

🅾️ **Objective-C · Process Pixels in Place and Into New Data**

```objc
NSMutableData *pixels = [NSMutableData dataWithLength:12];
[processor processInPlace:layout data:pixels error:&error];
PolyGlueObjcData *gray = [processor process:layout data:pixels error:&error];
NSData *copy = [gray bytesWithError:&error];
```

`dataWithBytesOfData:error:` makes a snapshot of an `NSData`, and `bytesWithError:` copies the native bytes back. `readBytes:error:` and `writeBytes:error:` pass a pointer that is valid only inside the block, while a lease pins the bytes. `getCopies:bytes:` reports the copies the runtime made. [examples/camera](../../examples/camera) checks them exactly.

An Objective-C implementation receives buffers too. A `DataView` arrives as its own `NSData *` and a `MutableDataView` as its own `NSMutableData *`. The bytes you leave in the mutable data go back to the caller when your method returns, so keep its length, because a different length fails the call. A `DataRef` arrives as your own `PolyGlueObjcData *`, so you can keep it, and one you return goes to C++ without a copy. A block passed as a callback receives buffers the same way. A `DataRef` inside a record, an optional, a list, a map value or a `Result` follows the same rules in both directions, so the implementation may keep the one it receives.

📄 **IDL · Describe a Retoucher Written in Objective-C**

```idl
interface Retoucher +objc {
    measure(photo: DataView): uint32;
    brighten(photo: MutableDataView): void;
    pin(photo: DataRef): void;
    print(size: int32): DataRef;
}
```

🅾️ **Objective-C · Retouch the Photo C++ Lends**

```objc
- (BOOL)brighten:(NSMutableData *)photo error:(NSError *_Nullable *_Nullable)error {
    uint8_t *bytes = photo.mutableBytes;

    for (NSUInteger index = 0; index < photo.length; index++) {
        bytes[index] += 10;
    }

    return YES;
}

- (BOOL)pin:(PolyGlueObjcData *)photo error:(NSError *_Nullable *_Nullable)error {
    storedPinned = photo;
    return YES;
}

- (nullable PolyGlueObjcData *)print:(int32_t)size error:(NSError *_Nullable *_Nullable)error {
    NSMutableData *bytes = [NSMutableData dataWithLength:(NSUInteger)size];
    uint8_t *printed = bytes.mutableBytes;

    for (int32_t index = 0; index < size; index++) {
        printed[index] = (uint8_t)(7 + index);
    }

    return [PolyGlueObjcData dataWithBytesOfData:bytes error:error];
}
```

This comes from [objc-timeline-retoucher.m](../../examples/apple/objc/timeline/objc-timeline-retoucher.m).

An async operation takes and returns a `DataRef` too, in both directions. The operation keeps its own reference until it completes, so the implementation may read it on another queue.

📄 **IDL · Develop a Photo Asynchronously**

```idl
interface Retoucher +objc {
    async develop(photo: DataRef): DataRef;
}
```

🅾️ **Objective-C · Develop the Photo C++ Passes**

```objc
- (void)develop:(PolyGlueObjcData *)photo completion:(void (^)(PolyGlueObjcData *_Nullable result, NSError *_Nullable error))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        NSError *error = nil;
        NSMutableData *bytes = [[photo bytesWithError:&error] mutableCopy];

        if (bytes == nil) {
            completion(nil, error);
            return;
        }

        uint8_t *developed = bytes.mutableBytes;

        for (NSUInteger index = 0; index < bytes.length; index++) {
            developed[index] += 1;
        }

        completion([PolyGlueObjcData dataWithBytesOfData:bytes error:&error], error);
    });
}
```

🅾️ **Objective-C · Develop a Photo in C++**

```objc
[timeline develop:photo completion:^(PolyGlueObjcData *_Nullable result, NSError *_Nullable error) {
    NSData *developed = [result bytesWithError:nil];
}];
```

A `DataRef` also crosses inside the records, lists and optionals of an async operation. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Proofs Asynchronously**

```idl
interface Retoucher +objc {
    async mount(proofs: list<Proof>): optional<Proof>;
}

interface Timeline +cpp {
    async album(proof: Proof): list<Proof>;
}
```

🅾️ **Objective-C · Mount the Proofs C++ Passes**

```objc
- (void)mount:(NSArray<TimelineProof *> *)proofs completion:(void (^)(TimelineProof *_Nullable result, NSError *_Nullable error))completion {
    TimelineProof *last = proofs.lastObject;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(last == nil ? nil : [[TimelineProof alloc] initWithPhoto:last.photo caption:[last.caption stringByAppendingString:@" mounted"]], nil);
    });
}
```

🅾️ **Objective-C · Build an Album in C++**

```objc
[timeline album:proof completion:^(NSArray<TimelineProof *> *_Nullable proofs, NSError *_Nullable error) {
    NSData *first = [proofs.firstObject.photo bytesWithError:nil];
}];
```

🅾️ **Objective-C · Tint a Photo in a Block**

```objc
NSString *tinted = [timeline tint:^PolyGlueObjcData *_Nullable(NSMutableData *photo, PolyGlueObjcData *shade, NSError *_Nullable *_Nullable tintError) {
    uint8_t *bytes = photo.mutableBytes;

    for (NSUInteger index = 0; index < photo.length; index++) {
        bytes[index] += 9;
    }

    const uint8_t print[] = {4, 2};
    return [PolyGlueObjcData dataWithBytesOfData:[NSData dataWithBytes:print length:sizeof(print)] error:tintError];
} error:&error];
```

## 🚀 Next Steps

- [IDL feature guide](../idl-feature-guide.md)
- [Cross-layer calls](../cross-layer-calls.md)
- [Configuration](../configuration.md)
- [Getting started](../getting-started.md)
