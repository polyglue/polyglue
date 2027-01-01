# 🧲 External Types

Your app may already have its own types, such as a `Distance` or a `GeoPoint` class. An external type lets PolyGlue pass them between languages, so your code never sees a generated copy. Each language keeps its own class, and a small adapter you write turns it into a simple value and back.

This page uses a `Distance` value and a `Marker` object in every language. The code comes from [examples/native-external-types](../examples/native-external-types), which CI runs.

## 🗺️ Contents

- [🧭 How It Works](#-how-it-works)
- [📄 Describe the Type](#-describe-the-type)
- [✍️ Write the Adapters](#-write-the-adapters)
- [🧷 Share a Live Object](#-share-a-live-object)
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

- `representation` is a number, a `bool`, a `string`, `bytes`, a `date`, a `time`, a `timestamp`, a `duration`, a `uuid`, or a record, enum, flags or variant of the same module, written as `geo.GeoPointValue`.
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
const double detour = 250.0;
const geo_leg leg = {.length = 1000.0, .detour = &detour};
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

The adapter includes the header of every generated type it uses, such as `geo/GeoPointValue.hpp` when a record is the representation. Your own type must not include generated headers, because the generated API includes your type.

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
public struct Distance: Sendable, Swift.Equatable {
    public let meters: Double

    public init(meters: Double) {
        self.meters = meters
    }
}
```

🍎 **Swift · Write the Adapter**

```swift
import Maps

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
enum DistanceAdapter {
    static func toRepresentation(_ value: Distance) throws -> Double {
        try validated(value.meters)
    }

    static func fromRepresentation(_ value: Double) throws -> Distance {
        Distance(meters: try validated(value))
    }

    private static func validated(_ meters: Double) throws -> Double {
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

The host type and the adapter come from one ES module each. A relative path starts from the generated script, `generated/js/geo.mjs`, so the paths below name files in the `wasm` folder next to `module.yaml`. The path starts from the module that declares the type, and another module that uses the type imports the same file. A package name, such as `maps/distance.mjs`, works too.

📄 **YAML · Map the Type for JavaScript**

```yaml
targets:
  wasm:
    type: Distance
    imports: [../../wasm/distance.mjs]
    adapter:
      type: DistanceAdapter
      imports: [../../wasm/distance-adapter.mjs]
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

## 🧷 Share a Live Object

A `Distance` is a value: each language gets its own copy. Some types are live objects instead. A `Marker` on a map runs its owner's code when someone taps it, and a copy could not do that. Such a type is a resource, and its representation is an interface.

- The app keeps its own `Marker` class in every language.
- A small class, the handle, implements the interface for one marker. It is what crosses to the other languages.
- The adapter wraps a marker in a handle, and wraps a handle it receives in a marker of its own language.

A tap in any language then reaches the code of the language that made the marker. The marker lives while any language still holds it.

📄 **IDL · Declare the Interface of the Object** (`geo.idl`)

```idl
interface MarkerHandle {
    title(): string;
    tap(): int32;
}

interface MarkerBoard +cpp {
    static create(): MarkerBoard;
    place(marker: Marker): Marker;
    landmark(title: string): Marker;
    tapAll(markers: list<Marker>): int32;
}
```

The descriptor names the interface and says that the type is a resource. Each language has the same entry as for a value.

📄 **YAML · Describe the Resource** (`types/marker.yaml`)

```yaml
schema_version: 1
name: Marker
version: "1.0.0"
representation: geo.MarkerHandle
semantics: resource
ownership: owned
targets:
  cpp:
    type: app::maps::Marker
    includes: [app/maps/marker.hpp]
    adapter:
      type: app::maps::MarkerAdapter
      includes: [app/maps/marker-adapter.hpp]
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

### ⚙️ C Markers

C uses the interface itself.

⚙️ **C · Tap a Marker**

```c
geo_marker_handle_ref tower = POLYGLUE_TOKEN_INIT;
int32_t taps = 0;

if (geo_marker_board_landmark(board, polyglue_text("Tower"), &tower, NULL) == POLYGLUE_OK && geo_marker_handle_tap(tower, &taps, NULL) == POLYGLUE_OK) {
    printf("Tapped %d time\n", taps);
}

polyglue_provider_clear(&tower);
```

### 🟦 C++ Markers

🟦 **C++ · Keep Your Marker**

```cpp
#include <cstdint>
#include <functional>
#include <string>
#include <utility>

namespace app::maps {

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
class Marker {
   public:
    using Action = std::function<std::int32_t()>;

    Marker(std::string title, Action onTap) : storedTitle(std::move(title)), storedOnTap(std::move(onTap)) {}

    const std::string& title() const { return storedTitle; }

    std::int32_t tap() const { return storedOnTap(); }

   private:
    std::string storedTitle;
    Action storedOnTap;
};

}  // namespace app::maps
```

🟦 **C++ · Write the Handle**

```cpp
#include <app/maps/marker.hpp>
#include <cstdint>
#include <string>
#include <utility>

namespace app::maps {

// Lets other languages reach a marker of the app.
class MarkerHandle final : public geo::MarkerHandle {
   public:
    explicit MarkerHandle(Marker marker) : storedMarker(std::move(marker)) {}

    std::string title() override { return storedMarker.title(); }

    std::int32_t tap() override { return storedMarker.tap(); }

   private:
    Marker storedMarker;
};

}  // namespace app::maps
```

🟦 **C++ · Write the Marker Adapter**

```cpp
#include <app/maps/marker-handle.hpp>
#include <app/maps/marker.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace app::maps {

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
class MarkerAdapter {
   public:
    static std::shared_ptr<geo::MarkerHandle> toRepresentation(const Marker& value) {
        (void)validated(value.title());
        return std::make_shared<MarkerHandle>(value);
    }

    static Marker fromRepresentation(const std::shared_ptr<geo::MarkerHandle>& value) {
        auto title = validated(value->title());

        // clang-format off
        return Marker(std::move(title), [value] { return value->tap(); });
        // clang-format on
    }

   private:
    static std::string validated(std::string title) {
        if (title.empty()) {
            throw std::invalid_argument("The marker has no title");
        }

        return title;
    }
};

}  // namespace app::maps
```

🟦 **C++ · Implement the Board**

```cpp
std::int32_t tapAll(std::vector<app::maps::Marker> markers) override {
    std::int32_t taps = 0;

    for (const auto& marker : markers) {
        taps += marker.tap();
    }

    return taps;
}
```

🟦 **C++ · Place a Marker**

```cpp
auto board = geo::MarkerBoard::create();
auto flag = app::maps::Marker("Flag", [] { return 1; });
auto placed = board->place(flag);
auto tower = board->landmark("Tower");
auto taps = board->tapAll({placed, tower});
```

### 🍎 Swift Markers

🍎 **Swift · Keep Your Marker**

```swift
// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
public final class Marker: Sendable {
    public let title: String
    private let onTap: @Sendable () throws -> Int32

    public init(title: String, onTap: @escaping @Sendable () throws -> Int32) {
        self.title = title
        self.onTap = onTap
    }

    public func tap() throws -> Int32 {
        try onTap()
    }
}
```

🍎 **Swift · Write the Handle**

```swift
import Maps

// Lets other languages reach a marker of the app.
final class AppMarkerHandle: MarkerHandle, Sendable {
    private let marker: Marker

    init(marker: Marker) {
        self.marker = marker
    }

    func title() throws -> String {
        marker.title
    }

    func tap() throws -> Int32 {
        try marker.tap()
    }
}
```

🍎 **Swift · Write the Marker Adapter**

```swift
import Maps

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
enum MarkerAdapter {
    static func toRepresentation(_ value: Marker) throws -> any MarkerHandle & Sendable {
        _ = try validated(value.title)
        return AppMarkerHandle(marker: value)
    }

    static func fromRepresentation(_ value: any MarkerHandle & Sendable) throws -> Marker {
        Marker(title: try validated(value.title())) { try value.tap() }
    }

    private static func validated(_ title: String) throws -> String {
        guard !title.isEmpty else {
            throw MapError.untitledMarker
        }

        return title
    }
}
```

🍎 **Swift · Place a Marker**

```swift
let board = try MarkerBoard.create()
let flag = Marker(title: "Flag") { 1 }
let placed = try board.place(marker: flag)
let tower = try board.landmark(title: "Tower")
let taps = try board.tapAll(markers: [placed, tower])
```

### 🅾️ Objective-C Markers

🅾️ **Objective-C · Declare Your Marker**

```objc
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
@interface MAPMarker : NSObject

@property(nonatomic, readonly, copy) NSString *title;

- (instancetype)initWithTitle:(NSString *)title onTap:(int32_t (^)(void))onTap NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
- (int32_t)tap;

@end

NS_ASSUME_NONNULL_END
```

🅾️ **Objective-C · Declare the Handle**

```objc
#import "geo-marker-handle.h"

@class MAPMarker;

NS_ASSUME_NONNULL_BEGIN

// Lets other languages reach a marker of the app.
@interface MAPMarkerHandle : NSObject <GeoMarkerHandle>

- (instancetype)initWithMarker:(MAPMarker *)marker NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
```

🅾️ **Objective-C · Write the Handle**

```objc
#import "MAPMarkerHandle.h"

#import "MAPMarker.h"

@implementation MAPMarkerHandle {
    MAPMarker *storedMarker;
}

- (instancetype)initWithMarker:(MAPMarker *)marker {
    self = [super init];

    if (self != nil) {
        storedMarker = marker;
    }

    return self;
}

- (nullable NSString *)titleWithError:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return storedMarker.title;
}

- (BOOL)tapWithResult:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = [storedMarker tap];
    return YES;
}

@end
```

🅾️ **Objective-C · Declare the Marker Adapter**

```objc
#import <Foundation/Foundation.h>

@class MAPMarker;
@protocol GeoMarkerHandle;

NS_ASSUME_NONNULL_BEGIN

// Converts between the app's MAPMarker and the interface other languages tap it through, and rejects a marker without a title in both directions. It returns nil with an error for a marker it rejects.
@interface MAPMarkerAdapter : NSObject

+ (nullable id<GeoMarkerHandle>)toRepresentation:(MAPMarker *)value error:(NSError *_Nullable *_Nullable)error;
+ (nullable MAPMarker *)fromRepresentation:(id<GeoMarkerHandle>)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
```

🅾️ **Objective-C · Write the Marker Adapter**

```objc
#import "MAPMarkerAdapter.h"

#import "MAPMarker.h"
#import "MAPMarkerHandle.h"

@implementation MAPMarkerAdapter

+ (BOOL)validTitle:(NSString *)title error:(NSError *_Nullable *_Nullable)error {
    if (title.length > 0) {
        return YES;
    }

    if (error != NULL) {
        *error = [NSError errorWithDomain:@"MAPMarker" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The marker has no title"}];
    }

    return NO;
}

+ (nullable id<GeoMarkerHandle>)toRepresentation:(MAPMarker *)value error:(NSError *_Nullable *_Nullable)error {
    return [self validTitle:value.title error:error] ? [[MAPMarkerHandle alloc] initWithMarker:value] : nil;
}

+ (nullable MAPMarker *)fromRepresentation:(id<GeoMarkerHandle>)value error:(NSError *_Nullable *_Nullable)error {
    NSString *title = [value titleWithError:error];

    if (title == nil || ![self validTitle:title error:error]) {
        return nil;
    }

    int32_t (^onTap)(void) = ^int32_t {
        int32_t taps = -1;
        return [value tapWithResult:&taps error:nil] ? taps : -1;
    };
    return [[MAPMarker alloc] initWithTitle:title onTap:onTap];
}

@end
```

🅾️ **Objective-C · Place a Marker**

```objc
GeoMarkerBoard *board = [GeoMarkerBoard createWithError:&error];
int32_t (^onTap)(void) = ^int32_t {
    return 1;
};
MAPMarker *flag = [[MAPMarker alloc] initWithTitle:@"Flag" onTap:onTap];
MAPMarker *placed = [board place:flag error:&error];
MAPMarker *tower = [board landmark:@"Tower" error:&error];
int32_t taps = 0;
[board tapAll:@[ placed, tower ] result:&taps error:&error];
```

### 🤖 Kotlin Markers

🤖 **Kotlin · Keep Your Marker**

```kotlin
package app.maps

import java.util.function.IntSupplier

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
class Marker(val title: String, private val onTap: IntSupplier) {
    fun tap(): Int = onTap.asInt
}
```

🤖 **Kotlin · Write the Handle**

```kotlin
package app.maps

import geo.MarkerHandle

// Lets other languages reach a marker of the app.
class AppMarkerHandle(private val marker: Marker) : MarkerHandle {
    override fun title(): String = marker.title

    override fun tap(): Int = marker.tap()
}
```

🤖 **Kotlin · Write the Marker Adapter**

```kotlin
package app.maps

import geo.MarkerHandle

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
object MarkerAdapter {
    @JvmStatic
    fun toRepresentation(value: Marker): MarkerHandle = AppMarkerHandle(value.also { validated(it.title) })

    @JvmStatic
    fun fromRepresentation(value: MarkerHandle): Marker = Marker(validated(value.title())) { value.tap() }

    private fun validated(title: String): String {
        require(title.isNotEmpty()) { "The marker has no title" }

        return title
    }
}
```

🤖 **Kotlin · Place a Marker**

```kotlin
val board = MarkerBoard.create()
val flag = Marker("Flag") { 1 }
val placed = board.place(flag)
val tower = board.landmark("Tower")
val taps = board.tapAll(listOf(placed, tower))
```

### ☕ Java Markers

☕ **Java · Keep Your Marker**

```java
package app.maps;

import java.util.function.IntSupplier;

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
public final class Marker {
    private final String title;
    private final IntSupplier onTap;

    public Marker(String title, IntSupplier onTap) {
        this.title = title;
        this.onTap = onTap;
    }

    public String title() {
        return title;
    }

    public int tap() {
        return onTap.getAsInt();
    }
}
```

☕ **Java · Write the Handle**

```java
package app.maps;

import geo.MarkerHandle;

// Lets other languages reach a marker of the app.
public final class AppJavaMarkerHandle implements MarkerHandle {
    private final Marker marker;

    public AppJavaMarkerHandle(Marker marker) {
        this.marker = marker;
    }

    @Override
    public String title() {
        return marker.title();
    }

    @Override
    public int tap() {
        return marker.tap();
    }
}
```

Kotlin and Java bindings each have a `MarkerHandle` interface of their own. An app that uses both writes a handle and an adapter for each, so the Java ones have their own names here.

☕ **Java · Write the Marker Adapter**

```java
package app.maps;

import geo.MarkerHandle;

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
public final class JavaMarkerAdapter {
    private JavaMarkerAdapter() {}

    public static MarkerHandle toRepresentation(Marker value) {
        validated(value.title());
        return new AppJavaMarkerHandle(value);
    }

    public static Marker fromRepresentation(MarkerHandle value) {
        return new Marker(validated(value.title()), value::tap);
    }

    private static String validated(String title) {
        if (title.isEmpty()) {
            throw new IllegalArgumentException("The marker has no title");
        }

        return title;
    }
}
```

☕ **Java · Place a Marker**

```java
MarkerBoard board = MarkerBoard.create();
Marker flag = new Marker("Flag", () -> 1);
Marker placed = board.place(flag);
Marker tower = board.landmark("Tower");
int taps = board.tapAll(List.of(placed, tower));
```

### 🎯 Dart Markers

🎯 **Dart · Keep Your Marker**

```dart
/// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
final class Marker {
  const Marker(this.title, this.onTap);

  final String title;
  final int Function() onTap;

  int tap() => onTap();
}
```

🎯 **Dart · Write the Handle**

```dart
import 'package:geo/geo.dart';
import 'package:maps/marker.dart';

/// Lets other languages reach a marker of the app.
final class AppMarkerHandle implements MarkerHandle {
  const AppMarkerHandle(this.marker);

  final Marker marker;

  @override
  String title() => marker.title;

  @override
  int tap() => marker.tap();
}
```

🎯 **Dart · Write the Marker Adapter**

```dart
import 'package:geo/geo.dart';
import 'package:maps/app_marker_handle.dart';
import 'package:maps/marker.dart';

/// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
final class MarkerAdapter {
  const MarkerAdapter._();

  static MarkerHandle toRepresentation(Marker value) {
    validated(value.title);
    return AppMarkerHandle(value);
  }

  static Marker fromRepresentation(MarkerHandle value) => Marker(validated(value.title()), value.tap);

  static String validated(String title) {
    if (title.isEmpty) {
      throw ArgumentError('The marker has no title');
    }

    return title;
  }
}
```

🎯 **Dart · Place a Marker**

```dart
final board = MarkerBoard.create();
final flag = Marker('Flag', () => 1);
final placed = board.place(flag);
final tower = board.landmark('Tower');
final taps = board.tapAll([placed, tower]);
```

### 🟨 JavaScript and TypeScript Markers

🟨 **JavaScript · Keep Your Marker**

```javascript
// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
export class Marker {
    constructor(title, onTap) {
        this.title = title;
        this.onTap = onTap;
        Object.freeze(this);
    }

    tap() {
        return this.onTap();
    }
}
```

An object literal can implement an interface, so JavaScript needs no handle class.

🟨 **JavaScript · Write the Marker Adapter**

```javascript
import { Marker } from "./marker.mjs";

function validated(title) {
    if (title === "") {
        throw new RangeError("The marker has no title");
    }

    return title;
}

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
export class MarkerAdapter {
    static toRepresentation(value) {
        if (!(value instanceof Marker)) {
            throw new TypeError("Expected a Marker");
        }

        validated(value.title);
        return { title: () => value.title, tap: () => value.tap() };
    }

    static fromRepresentation(value) {
        return new Marker(validated(value.title()), () => value.tap());
    }
}
```

🟨 **JavaScript · Place a Marker**

```javascript
await PolyGlue.load();
const board = MarkerBoard.create();
const flag = new Marker("Flag", () => 1);
const placed = board.place(flag);
const tower = board.landmark("Tower");
const taps = board.tapAll([placed, tower]);
```

🟨 **TypeScript · Declare Your Marker**

```typescript
export declare class Marker {
    constructor(title: string, onTap: () => number);
    readonly title: string;
    tap(): number;
}
```

🟨 **TypeScript · Place a Marker**

```typescript
const placed: Marker = board.place(new Marker("Flag", () => 1));
const taps: number = board.tapAll([placed]);
```

### 🐍 Python Markers

🐍 **Python · Keep Your Marker**

```python
from collections.abc import Callable


# The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
class Marker:
    def __init__(self, title: str, on_tap: Callable[[], int]) -> None:
        self.title = title
        self.on_tap = on_tap

    def tap(self) -> int:
        return self.on_tap()
```

🐍 **Python · Write the Handle**

```python
from geo.marker_handle import MarkerHandle

from maps.marker import Marker


# Lets other languages reach a marker of the app.
class AppMarkerHandle(MarkerHandle):
    def __init__(self, marker: Marker) -> None:
        self.marker = marker

    def title(self) -> str:
        return self.marker.title

    def tap(self) -> int:
        return self.marker.tap()
```

🐍 **Python · Write the Marker Adapter**

```python
from geo.marker_handle import MarkerHandle

from maps.app_marker_handle import AppMarkerHandle
from maps.marker import Marker


# Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
class MarkerAdapter:
    @staticmethod
    def to_representation(value: Marker) -> MarkerHandle:
        if not isinstance(value, Marker):
            raise TypeError(f"Expected a Marker, got {type(value).__name__}")

        MarkerAdapter.validated(value.title)
        return AppMarkerHandle(value)

    @staticmethod
    def from_representation(value: MarkerHandle) -> Marker:
        return Marker(MarkerAdapter.validated(value.title()), value.tap)

    @staticmethod
    def validated(title: str) -> str:
        if not title:
            raise ValueError("The marker has no title")

        return title
```

🐍 **Python · Place a Marker**

```python
board = MarkerBoard.create()
flag = Marker("Flag", lambda: 1)
placed = board.place(flag)
tower = board.landmark("Tower")
taps = board.tap_all([placed, tower])
```

### 🟪 C# Markers

🟪 **C# · Keep Your Marker**

```csharp
using System;

namespace App.Maps;

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
public sealed class Marker(string title, Func<int> onTap)
{
    public string Title { get; } = title;

    public int Tap() => onTap();
}
```

🟪 **C# · Write the Handle**

```csharp
using Geo;

namespace App.Maps;

// Lets other languages reach a marker of the app.
public sealed class AppMarkerHandle(Marker marker) : MarkerHandle
{
    public string Title() => marker.Title;

    public int Tap() => marker.Tap();
}
```

🟪 **C# · Write the Marker Adapter**

```csharp
using System;
using Geo;

namespace App.Maps;

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
public static class MarkerAdapter
{
    public static MarkerHandle ToRepresentation(Marker value)
    {
        Validated(value.Title);
        return new AppMarkerHandle(value);
    }

    public static Marker FromRepresentation(MarkerHandle value) => new(Validated(value.Title()), value.Tap);

    private static string Validated(string title)
    {
        if (title.Length == 0)
        {
            throw new ArgumentException("The marker has no title");
        }

        return title;
    }
}
```

🟪 **C# · Place a Marker**

```csharp
var board = MarkerBoard.Create();
var flag = new Marker("Flag", () => 1);
var placed = board.Place(flag);
var tower = board.Landmark("Tower");
var taps = board.TapAll([placed, tower]);
```

In a language with a garbage collector, a marker that came back from another language is released after the collector frees it, as [Memory](memory.md) explains.

## 🎯 Where You Can Use One

| Position | Works |
| --- | --- |
| Arguments and results of an operation, also of an `async` one | ✅ |
| Fields of records and cases of variants | ✅ |
| `list<T>`, `optional<T>`, `Result<T, E>` and the values of a `map` | ✅ |
| Arguments and results of callbacks | ✅ |
| The items of a `Stream<T>` | ✅ |
| Generic records, such as `Page<Distance>` | ✅ |
| Constants, `array<T>`, set elements, map keys and `WeakRef<T>` | ❌ |

A position that does not work stops the generation with an error that names the line of the IDL. The error is `NATIVE_UNSUPPORTED`, or `INVALID_KEY_TYPE` or `INVALID_ARRAY_ELEMENT` when the representation does not fit there either. Each position has a reason:

- A constant exists before any call, so nobody could handle an adapter that fails.
- An `array<T>` copies plain numbers in one block. Use `list<T>`, which converts each element.
- Two keys must compare the same way in every language, and PolyGlue cannot see how your class compares.
- A `WeakRef<T>` keeps nothing alive, and an adapter needs the object. Use `WeakRef` with the interface itself.

These rules hold for a language when it or C++ has an adapter, because every language compiles the C++ code too. When both have `expose_representation: true`, the type works in every position its representation does. A few more rules:

- A representation can own memory, such as a record with a `string`. The generated code keeps it until the call ends.
- When C++ exposes the representation, one module cannot use both `Page<GeoPoint>` and `Page<GeoPointValue>`, because they are the same C++ type. The generation stops with `NATIVE_NAME_COLLISION`.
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
#import <polyglue/objc/error.h>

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

A Swift adapter compiles in the same Swift target as the generated source, and imports the module of your app that declares the host type. Only the module that declares the external type compiles its adapter. A module that imports the type uses that conversion and imports only the module of the host type.

SwiftPM wants the adapters and the generated source of one target below one folder. Here both are in the `swift` folder, so the module YAML sends the Swift code there:

📄 **YAML · Put the Swift Code Next to the Adapters** (`module.yaml`)

```yaml
targets:
  swift:
    output: swift/generated
```

📁 **Files · The App Package**

```text
Package.swift
module.yaml
generated/support/          The PolyGlue support
include/  src/              Your C++ code
swift/
  Adapters/                 Your adapters, such as DistanceAdapter.swift
  Check/                    The app
  Maps/                     Your host types, such as Distance.swift
  generated/                The generated code: swift, c, cpp and bridge
```

🍎 **Swift · Describe the App Package** (`Package.swift`)

```swift
// swift-tools-version: 6.0
import PackageDescription

// An app package that builds the generated Geo module with the app's adapters. The file sits above every folder it builds, because SwiftPM builds only what is inside the package folder.
// The Geo target compiles the generated source and the adapters together, and depends on the app's Maps module, which declares the host types.
let support = "generated/support"

let package = Package(
    name: "GeoCheck",
    platforms: [.macOS(.v12)],
    targets: [
        .target(name: "PolyGlueRuntime", path: support, sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(support)/swift"),
        .target(name: "GeoC", dependencies: ["PolyGlueRuntime"], path: "swift/generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "Maps", path: "swift/Maps"),
        .target(name: "Geo", dependencies: ["GeoC", "Maps", "PolyGlue"], path: "swift", exclude: ["Check", "Maps", "generated/bridge", "generated/c", "generated/cpp"]),
        .target(name: "GeoCore", dependencies: ["PolyGlueRuntime"], path: ".", sources: ["swift/generated/bridge/common", "swift/generated/c/internal", "src/location-service.cpp"], publicHeadersPath: "include", cxxSettings: [.headerSearchPath("swift/generated"), .headerSearchPath("swift/generated/c"), .headerSearchPath("swift/generated/cpp"), .headerSearchPath("src"), .headerSearchPath("\(support)/cpp/include")]),
        .executableTarget(name: "GeoCheck", dependencies: ["Geo", "GeoCore", "Maps", "PolyGlue"], path: "swift/Check"),
    ],
    cxxLanguageStandard: .cxx20
)
```

The `Geo` target compiles `Adapters` and `generated/swift` together. `GeoC` has the C API of the module, and `GeoCore` compiles your C++ code with the generated C++ code.

💻 **Shell · Build and Run the App**

```bash
swift run -c release GeoCheck
```

[Swift Package and Xcode](build-integration.md#-swift-package-and-xcode) shows a package with several modules and a compiled C++ core.

## 🌐 Use Dart Web

The `dart` mapping also serves the browser, with the same class and the same adapter. Turn on Dart Web in the module YAML:

📄 **YAML · Run the Package in the Browser Too**

```yaml
targets:
  dart:
    web: true
    implementations: dart/lib/distance_adapter.dart
```

A page that also has JavaScript code keeps its own class through the `wasm` mapping of the same descriptor. [examples/native-external-types](../examples/native-external-types) uses one module YAML for every language, and CI runs its Dart code in Chromium.

## 📚 Next Steps

- [Configuration and command line](configuration.md) lists every module YAML key.
- [Diagnostics](diagnostics.md) explains each error code.
- [IDL feature guide](idl-feature-guide.md) covers the other types.
