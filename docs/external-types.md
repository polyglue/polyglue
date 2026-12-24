# 🧲 External Types

Your app may already have its own types, such as a `Distance` or a `GeoPoint` class. An external type lets PolyGlue pass them between languages, so your code never sees a generated copy. Each language keeps its own class, and a small adapter you write turns it into a simple value and back.

This page uses one `Distance` type in every language. The code comes from [examples/native-external-types](../examples/native-external-types), which CI runs.

## 🗺️ Contents

- [🧭 How It Works](#-how-it-works)
- [📄 Describe the Type](#-describe-the-type)
- [✍️ Write the Adapters](#-write-the-adapters)
- [🎯 Where You Can Use One](#-where-you-can-use-one)
- [🚨 Reject a Bad Value](#-reject-a-bad-value)
- [🍎 Build a Swift Module With Adapters](#-build-a-swift-module-with-adapters)
- [🌐 Use Dart Web](#-use-dart-web)
- [📚 Next Steps](#-next-steps)

## 🧭 How It Works

| Word | Meaning | In the example |
| --- | --- | --- |
| Host type | The class your app already has in one language | `app::maps::Distance` in C++ |
| Representation | The simple value that crosses between languages | `float64`, the distance in meters |
| Adapter | Two functions you write, one for each direction | `DistanceAdapter` |
| Descriptor | A YAML file that names the three for each language | `types/distance.yaml` |

A call from Swift to C++ goes through both adapters: the Swift adapter turns `Distance` into a number, and the C++ adapter turns the number into the C++ `Distance`.

## 📄 Describe the Type

List the descriptor in the module YAML.

📄 **YAML · Add the Type to the Module** (`module.yaml`)

```yaml
module:
  name: geo
sources: [geo.idl]
external_types:
  - types/distance.yaml
targets:
  cpp: {}
  swift: {}
```

The IDL uses the name of the descriptor like any other type.

📄 **IDL · Use the Type** (`geo.idl`)

```idl
record Leg {
    length: Distance;
    detour: optional<Distance>;
}

interface LocationService +cpp {
    static create(): LocationService;
    leg(length: Distance, detour: optional<Distance>): Leg;
    remaining(leg: Leg, walked: Distance): Distance;
}
```

The descriptor starts with the type itself, and then has one entry for each language you generate.

📄 **YAML · Describe the Type** (`types/distance.yaml`)

```yaml
schema_version: 1
name: Distance
version: "1.0.0"
representation: float64
semantics: value
ownership: value
targets:
  cpp:
    type: app::maps::Distance
    includes: [app/maps/distance.hpp]
    adapter:
      type: app::maps::DistanceAdapter
      includes: [app/maps/distance-adapter.hpp]
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

- `representation` is a number, a `bool`, or a record, enum, flags or variant of the same module, written as `geo.GeoPointValue`.
- `version` is the version of your type. Change it when the meaning of the value changes.
- `to_representation` and `from_representation` are the names of the two adapter functions.
- `expose_representation: true`, alone under a target, skips the adapter. That language uses the plain representation.

A target that you generate and the descriptor does not name stops the generation with an error, so no language is forgotten.

## ✍️ Write the Adapters

The adapter in each language is a type with two static functions. A function that fails rejects the value, as [Reject a Bad Value](#-reject-a-bad-value) shows.

### ⚙️ C

C has no classes, so it uses the representation directly.

📄 **YAML · Expose the Representation in C**

```yaml
targets:
  c:
    expose_representation: true
```

⚙️ **C · Pass a Distance**

```c
const geo_optional_external_geo_distance detour = {1, 250.0};
const geo_leg leg = {1000.0, detour};
double meters = 0.0;

if (geo_location_service_remaining(service, leg, 400.0, &meters, NULL) == POLYGLUE_OK) {
    printf("%.0f meters left\n", meters);
}
```

### 🟦 C++

🟦 **C++ · Keep Your Class**

```cpp
namespace app::maps {

// The distance in meters the app already uses, which PolyGlue never generates.
class Distance {
   public:
    explicit Distance(double meters) : storedMeters(meters) {}

    double meters() const { return storedMeters; }

   private:
    double storedMeters;
};

}  // namespace app::maps
```

🟦 **C++ · Write the Adapter**

```cpp
#include <app/maps/distance.hpp>
#include <cmath>
#include <stdexcept>

namespace app::maps {

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
class DistanceAdapter {
   public:
    static double toRepresentation(const Distance& value) { return validated(value.meters()); }

    static Distance fromRepresentation(double value) { return Distance(validated(value)); }

   private:
    static double validated(double meters) {
        if (!std::isfinite(meters) || meters < 0.0) {
            throw std::invalid_argument("The distance is negative");
        }

        return meters;
    }
};

}  // namespace app::maps
```

The generated headers declare the representation before they include the adapter, so an adapter for a record needs no include for it. When the adapter also uses another generated type, include the header of that type, such as `geo/leg.hpp`, and never `geo.hpp`.

🟦 **C++ · Implement the Service**

```cpp
app::maps::Distance remaining(geo::Leg leg, app::maps::Distance walked) override {
    const auto detour = leg.detour ? leg.detour->meters() : 0.0;
    return app::maps::Distance(leg.length.meters() + detour - walked.meters());
}
```

🟦 **C++ · Pass a Distance**

```cpp
auto service = geo::LocationService::create();
auto leg = service->leg(app::maps::Distance(1000.0), app::maps::Distance(250.0));
auto left = service->remaining(leg, app::maps::Distance(400.0));
```

### 🍎 Swift

The host type lives in a module of its own, here `Maps`, that `imports` names. The adapter compiles into the generated module, as [Build a Swift Module With Adapters](#-build-a-swift-module-with-adapters) shows.

📄 **YAML · Map the Type for Swift**

```yaml
targets:
  swift:
    type: Maps.Distance
    imports: [Maps]
    adapter:
      type: DistanceAdapter
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

🍎 **Swift · Keep Your Type**

```swift
// The distance in meters the app already uses, which PolyGlue never generates.
public struct Distance: Swift.Sendable, Swift.Equatable {
    public let meters: Swift.Double

    public init(meters: Swift.Double) {
        self.meters = meters
    }
}
```

🍎 **Swift · Write the Adapter**

```swift
import Maps

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
enum DistanceAdapter {
    static func toRepresentation(_ value: Distance) throws -> Swift.Double {
        try validated(value.meters)
    }

    static func fromRepresentation(_ value: Swift.Double) throws -> Distance {
        Distance(meters: try validated(value))
    }

    private static func validated(_ meters: Swift.Double) throws -> Swift.Double {
        guard meters.isFinite, meters >= 0.0 else {
            throw MapError.negativeDistance
        }

        return meters
    }
}
```

🍎 **Swift · Pass a Distance**

```swift
let service = try LocationService.create()
let leg = try service.leg(length: Distance(meters: 1000.0), detour: Distance(meters: 250.0))
let left = try service.remaining(leg: leg, walked: Distance(meters: 400.0))
```

### 🅾️ Objective-C

The host type is a class. An adapter returns `nil` to reject a value, so a number, a `bool`, an enum or flags cross the adapter as an `NSNumber`. A record crosses as its generated class.

📄 **YAML · Map the Type for Objective-C**

```yaml
targets:
  objc:
    type: MAPDistance
    includes: [MAPDistance.h]
    adapter:
      type: MAPDistanceAdapter
      includes: [MAPDistanceAdapter.h]
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

🅾️ **Objective-C · Declare Your Class**

```objc
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// The distance in meters the app already uses, which PolyGlue never generates.
@interface MAPDistance : NSObject

@property(nonatomic, readonly) double meters;

- (instancetype)initWithMeters:(double)meters NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
```

🅾️ **Objective-C · Declare the Adapter**

```objc
#import <Foundation/Foundation.h>

@class MAPDistance;

NS_ASSUME_NONNULL_BEGIN

// Converts between the app's MAPDistance and the meters that cross languages, which an NSNumber holds, and rejects a negative distance in both directions by returning nil with an error.
@interface MAPDistanceAdapter : NSObject

+ (nullable NSNumber *)toRepresentation:(MAPDistance *)value error:(NSError *_Nullable *_Nullable)error;
+ (nullable MAPDistance *)fromRepresentation:(NSNumber *)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
```

🅾️ **Objective-C · Write the Adapter**

```objc
#import "MAPDistanceAdapter.h"

#import "MAPDistance.h"

#include <math.h>

@implementation MAPDistanceAdapter

+ (BOOL)validMeters:(double)meters error:(NSError *_Nullable *_Nullable)error {
    if (isfinite(meters) && meters >= 0.0) {
        return YES;
    }

    if (error != NULL) {
        *error = [NSError errorWithDomain:@"MAPDistance" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The distance is negative"}];
    }

    return NO;
}

+ (nullable NSNumber *)toRepresentation:(MAPDistance *)value error:(NSError *_Nullable *_Nullable)error {
    return [self validMeters:value.meters error:error] ? @(value.meters) : nil;
}

+ (nullable MAPDistance *)fromRepresentation:(NSNumber *)value error:(NSError *_Nullable *_Nullable)error {
    return [self validMeters:value.doubleValue error:error] ? [[MAPDistance alloc] initWithMeters:value.doubleValue] : nil;
}

@end
```

🅾️ **Objective-C · Pass a Distance**

```objc
GeoLocationService *service = [GeoLocationService createWithError:&error];
MAPDistance *length = [[MAPDistance alloc] initWithMeters:1000.0];
MAPDistance *detour = [[MAPDistance alloc] initWithMeters:250.0];
GeoLeg *leg = [service leg:length detour:detour error:&error];
MAPDistance *left = [service remaining:leg walked:[[MAPDistance alloc] initWithMeters:400.0] error:&error];
```

### 🤖 Kotlin

📄 **YAML · Map the Type for Kotlin**

```yaml
targets:
  kotlin:
    type: app.maps.Distance
    imports: [app.maps.Distance, app.maps.DistanceAdapter]
    adapter:
      type: app.maps.DistanceAdapter
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

🤖 **Kotlin · Keep Your Class**

```kotlin
package app.maps

// The distance in meters the app already uses, which PolyGlue never generates.
data class Distance(val meters: Double)
```

🤖 **Kotlin · Write the Adapter**

```kotlin
package app.maps

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions. Java calls the same functions as static methods.
object DistanceAdapter {
    @JvmStatic
    fun toRepresentation(value: Distance): Double = validated(value.meters)

    @JvmStatic
    fun fromRepresentation(value: Double): Distance = Distance(validated(value))

    private fun validated(meters: Double): Double {
        require(meters.isFinite() && meters >= 0.0) { "The distance is negative" }

        return meters
    }
}
```

🤖 **Kotlin · Pass a Distance**

```kotlin
val service = LocationService.create()
val leg = service.leg(Distance(1000.0), Distance(250.0))
val left = service.remaining(leg, Distance(400.0))
```

### ☕ Java

Java can use the Kotlin class and adapter above, because `@JvmStatic` makes the functions static methods. An app without Kotlin writes them in Java.

📄 **YAML · Map the Type for Java**

```yaml
targets:
  java:
    type: app.maps.Distance
    imports: [app.maps.Distance, app.maps.DistanceAdapter]
    adapter:
      type: app.maps.DistanceAdapter
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

☕ **Java · Write the Adapter in Java**

```java
package app.maps;

public final class DistanceAdapter {
    private DistanceAdapter() {}

    public static double toRepresentation(Distance value) {
        return validated(value.meters());
    }

    public static Distance fromRepresentation(double value) {
        return new Distance(validated(value));
    }

    private static double validated(double meters) {
        if (!Double.isFinite(meters) || meters < 0.0) {
            throw new IllegalArgumentException("The distance is negative");
        }

        return meters;
    }
}
```

An unsigned number is a different type in each language: `uint8` is `UByte` in Kotlin and `short` in Java. A module that generates both needs one adapter for each when its representation is unsigned.

☕ **Java · Pass a Distance**

```java
LocationService service = LocationService.create();
Leg leg = service.leg(new Distance(1000.0), new Distance(250.0));
Distance left = service.remaining(leg, new Distance(400.0));
```

### 🎯 Dart

The class and the adapter are libraries of your app package. Name that package with `targets.dart.implementations`, a path to one of its libraries, in the module YAML.

📄 **YAML · Map the Type for Dart**

```yaml
targets:
  dart:
    type: Distance
    imports: [package:maps/distance.dart]
    adapter:
      type: DistanceAdapter
      imports: [package:maps/distance_adapter.dart]
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

🎯 **Dart · Keep Your Class**

```dart
/// The distance in meters the app already uses, which PolyGlue never generates.
final class Distance {
  const Distance(this.meters);

  final double meters;

  @override
  bool operator ==(Object other) => other is Distance && other.meters == meters;

  @override
  int get hashCode => meters.hashCode;

  @override
  String toString() => 'Distance($meters)';
}
```

🎯 **Dart · Write the Adapter**

```dart
import 'package:maps/distance.dart';

/// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
final class DistanceAdapter {
  const DistanceAdapter._();

  static double toRepresentation(Distance value) => validated(value.meters);

  static Distance fromRepresentation(double value) => Distance(validated(value));

  static double validated(double meters) {
    if (!meters.isFinite || meters < 0.0) {
      throw ArgumentError('The distance is negative');
    }

    return meters;
  }
}
```

🎯 **Dart · Pass a Distance**

```dart
final service = LocationService.create();
final leg = service.leg(const Distance(1000.0), const Distance(250.0));
final left = service.remaining(leg, const Distance(400.0));
```

### 🟨 JavaScript and TypeScript

Keep both modules next to the generated module, or name a package. The host type and the adapter come from one ES module each. When several modules of one app use the type, name a package, such as `maps/distance.mjs`, so every generated module imports the same class.

📄 **YAML · Map the Type for JavaScript**

```yaml
targets:
  wasm:
    type: Distance
    imports: [./distance.mjs]
    adapter:
      type: DistanceAdapter
      imports: [./distance-adapter.mjs]
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

🟨 **JavaScript · Keep Your Class**

```javascript
// The distance in meters the app already uses, which PolyGlue never generates.
export class Distance {
  constructor(meters) {
    this.meters = meters;
    Object.freeze(this);
  }

  equals(other) {
    return other instanceof Distance && other.meters === this.meters;
  }
}
```

🟨 **JavaScript · Write the Adapter**

```javascript
import { Distance } from "./distance.mjs";

function validated(meters) {
  if (!(meters >= 0 && Number.isFinite(meters))) {
    throw new RangeError("The distance is negative");
  }

  return meters;
}

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
export class DistanceAdapter {
  static toRepresentation(value) {
    if (!(value instanceof Distance)) {
      throw new TypeError("Expected a Distance");
    }

    return validated(value.meters);
  }

  static fromRepresentation(value) {
    return new Distance(validated(value));
  }
}
```

🟨 **JavaScript · Pass a Distance**

```javascript
await PolyGlue.load();
const service = LocationService.create();
const leg = service.leg(new Distance(1000), new Distance(250));
const left = service.remaining(leg, new Distance(400));
```

🟨 **TypeScript · Declare Your Class** (`distance.d.mts`)

```typescript
export declare class Distance {
  constructor(meters: number);
  readonly meters: number;
  equals(other: unknown): boolean;
}
```

🟨 **TypeScript · Pass a Distance**

```typescript
const left: Distance = service.remaining(leg, new Distance(400));
```

### 🐍 Python

The module of the host type must not import the generated package. The module of the adapter may.

📄 **YAML · Map the Type for Python**

```yaml
targets:
  python:
    type: Distance
    imports: [maps.distance]
    adapter:
      type: DistanceAdapter
      imports: [maps.distance_adapter]
      to_representation: to_representation
      from_representation: from_representation
```

🐍 **Python · Keep Your Class**

```python
import dataclasses


# The distance in meters the app already uses, which PolyGlue never generates.
@dataclasses.dataclass(frozen=True, slots=True)
class Distance:
    meters: float
```

🐍 **Python · Write the Adapter**

```python
from maps.distance import Distance


# Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
class DistanceAdapter:
    @staticmethod
    def to_representation(value: Distance) -> float:
        if not isinstance(value, Distance):
            raise TypeError(f"Expected a Distance, got {type(value).__name__}")

        return DistanceAdapter.validated(value.meters)

    @staticmethod
    def from_representation(value: float) -> Distance:
        return Distance(DistanceAdapter.validated(value))

    @staticmethod
    def validated(meters: float) -> float:
        if not 0 <= meters < float("inf"):
            raise ValueError("The distance is negative")

        return meters
```

🐍 **Python · Pass a Distance**

```python
service = LocationService.create()
leg = service.leg(Distance(1000), Distance(250))
left = service.remaining(leg, Distance(400))
```

### 🟪 C#

The mapping gives full names with their namespace and has no `imports`. The host type can be a class or a struct.

📄 **YAML · Map the Type for C#**

```yaml
targets:
  csharp:
    type: App.Maps.Distance
    adapter:
      type: App.Maps.DistanceAdapter
      to_representation: ToRepresentation
      from_representation: FromRepresentation
```

🟪 **C# · Keep Your Class**

```csharp
namespace App.Maps;

// The distance in meters the app already uses, which PolyGlue never generates.
public sealed record Distance(double Meters);
```

🟪 **C# · Write the Adapter**

```csharp
using System;

namespace App.Maps;

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
public static class DistanceAdapter
{
    public static double ToRepresentation(Distance value) => Validated(value.Meters);

    public static Distance FromRepresentation(double value) => new(Validated(value));

    private static double Validated(double meters)
    {
        if (!double.IsFinite(meters) || meters < 0)
        {
            throw new ArgumentException("The distance is negative");
        }

        return meters;
    }
}
```

🟪 **C# · Pass a Distance**

```csharp
var service = LocationService.Create();
var leg = service.Leg(new Distance(1000), new Distance(250));
var left = service.Remaining(leg, new Distance(400));
```

## 🎯 Where You Can Use One

| Position | Works |
| --- | --- |
| Arguments and results of an operation, also of an `async` one | ✅ |
| Fields of records and cases of variants | ✅ |
| `optional<T>`, `Result<T, E>` and the values of a `map` | ✅ |
| `list<T>` when the representation is a record or a variant | ✅ |
| `list<T>` when the representation is a number, a `bool`, an enum, flags or text | ❌ |
| Arguments and results of callbacks, and the items of a `Stream` | C++ only |
| Constants, set elements, map keys, `WeakRef<T>` and generic records | ❌ |

A position that does not work stops the generation with `NATIVE_UNSUPPORTED` and names the line of the IDL.

- A representation can own memory, such as a record with a `string`. It works in every position above, and the generated code keeps it until the call ends.
- Callbacks and streams convert only in C++. In the other languages, set `expose_representation: true`, and they use the plain representation there.
- Records that hold one compare it with its own equality in Objective-C, Kotlin, Java, Dart, Python and C#. In C++, Swift and JavaScript such a record has no comparison, so compare its fields.

## 🚨 Reject a Bad Value

The adapter is the place to check a value. When it throws, or returns `nil` in Objective-C, the call fails with the status `ConversionFailed`. The same happens when an adapter rejects the result of the call.

In the example, a negative distance is not valid.

⚙️ **C · Handle a Rejected Distance**

```c
if (geo_location_service_remaining(service, leg, -1.0, &meters, NULL) == POLYGLUE_CONVERSION_FAILED) {
    puts("The distance is not valid");
}
```

🟦 **C++ · Handle a Rejected Distance**

```cpp
try {
    service->remaining(leg, app::maps::Distance(-1.0));
} catch (const polyglue::RuntimeError& error) {
    if (error.status() == polyglue::Status::ConversionFailed) {
        std::puts("The distance is not valid");
    }
}
```

🍎 **Swift · Handle a Rejected Distance**

```swift
do {
    _ = try service.remaining(leg: leg, walked: Distance(meters: -1.0))
} catch let error as PolyGlueRuntimeError where error.status == .conversionFailed {
    print("The distance is not valid")
}
```

🅾️ **Objective-C · Handle a Rejected Distance**

```objc
MAPDistance *left = [service remaining:leg walked:[[MAPDistance alloc] initWithMeters:-1.0] error:&error];

if (left == nil && error.code == PolyGlueStatusConversionFailed) {
    NSLog(@"The distance is not valid");
}
```

🤖 **Kotlin · Handle a Rejected Distance**

```kotlin
try {
    service.remaining(leg, Distance(-1.0))
} catch (error: PolyGlueRuntimeError) {
    if (error.status == PolyGlueStatus.ConversionFailed) println("The distance is not valid")
}
```

☕ **Java · Handle a Rejected Distance**

```java
try {
    service.remaining(leg, new Distance(-1.0));
} catch (PolyGlueRuntimeError error) {
    if (error.getStatus() == PolyGlueStatus.ConversionFailed) {
        System.out.println("The distance is not valid");
    }
}
```

🎯 **Dart · Handle a Rejected Distance**

```dart
try {
  service.remaining(leg, const Distance(-1.0));
} on PolyGlueError catch (error) {
  if (error.status == PolyGlueStatus.conversionFailed) print('The distance is not valid');
}
```

🟨 **JavaScript · Handle a Rejected Distance**

```javascript
try {
  service.remaining(leg, new Distance(-1));
} catch (error) {
  if (error instanceof PolyGlueError && error.status === PolyGlueStatus.ConversionFailed) console.log("The distance is not valid");
}
```

🐍 **Python · Handle a Rejected Distance**

```python
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus

try:
    service.remaining(leg, Distance(-1))
except PolyGlueError as error:
    if error.status == PolyGlueStatus.CONVERSION_FAILED:
        print("The distance is not valid")
```

🟪 **C# · Handle a Rejected Distance**

```csharp
try
{
    service.Remaining(leg, new Distance(-1));
}
catch (PolyGlueException error) when (error.Status == PolyGlueStatus.ConversionFailed)
{
    Console.WriteLine("The distance is not valid");
}
```

## 🍎 Build a Swift Module With Adapters

A Swift adapter compiles inside the generated module, next to the generated source, and imports the module of your app that declares the host type. Only the module that declares the external type compiles its adapter. A module that imports the type uses that conversion and imports only the module of the host type. The generated folder cannot know that module, so it has no `Package.swift` when the module has a Swift adapter. Your app declares the target in its own package, with the generated folder inside it.

🍎 **Swift · Describe the App Package** (`Package.swift`)

```swift
// swift-tools-version: 6.0
import PackageDescription

// An app package that builds the generated Geo module with the app's adapters. The generated bundle sits in the generated folder.
// The Geo target compiles the generated source and the adapters together, and depends on the app's Maps module, which declares the host types.
let bundle = "generated"
let package = Package(
    name: "GeoCheck",
    platforms: [.macOS(.v12)],
    targets: [
        .target(name: "PolyGlueRuntime", path: "\(bundle)/support", sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .systemLibrary(name: "GeoNativeABI", path: "\(bundle)/native-abi"),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(bundle)/support/swift"),
        .target(name: "Maps", path: "Maps"),
        .target(name: "Geo", dependencies: ["Maps", "PolyGlue", "PolyGlueRuntime", "GeoNativeABI"], path: ".", exclude: ["Check", "Maps", "\(bundle)/native-abi", "\(bundle)/polyglue-abi.json", "\(bundle)/polyglue-manifest.json", "\(bundle)/support"], sources: ["Adapters", "\(bundle)/geo.swift"]),
        .executableTarget(name: "GeoCheck", dependencies: ["Geo", "Maps"], path: "Check", linkerSettings: [.linkedLibrary("geo-core"), .linkedLibrary("c++")]),
    ],
    cxxLanguageStandard: .cxx20
)
```

Build the C++ library with CMake as the [C++ guide](languages/cpp.md#-generate-and-build) shows, and give its folder to the linker.

💻 **Shell · Build the App Package**

```bash
swift build -c release -Xlinker -L/path/to/native
```

## 🌐 Use Dart Web

Dart Web calls the generated JavaScript module, and the Dart adapter converts the value. The JavaScript module must carry the plain representation, so its mapping has no adapter.

📄 **YAML · Expose the Representation to Dart Web**

```yaml
targets:
  wasm:
    expose_representation: true
```

An app that also has JavaScript code with its own class needs a second module YAML for it. See [examples/native-external-types/dart/web](../examples/native-external-types/dart/web) for a complete module.

## 📚 Next Steps

- [Configuration and command line](configuration.md) lists every module YAML key.
- [Diagnostics](diagnostics.md) explains each error code.
- [IDL feature guide](idl-feature-guide.md) covers the other types.
