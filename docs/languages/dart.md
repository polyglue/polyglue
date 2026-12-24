# 🎯 PolyGlue for Dart

PolyGlue lets Dart code and native code call each other inside one process. You describe your types and interfaces once in IDL. PolyGlue writes a Dart package that uses `dart:ffi`, plus a small C++ adapter that you compile into your native library. Dart can then call a C++ provider, and C++ can call a provider written in Dart. This page covers Dart Native, which means the Dart VM, AOT executables and Flutter apps.

## 🛠️ Generate and Build

This page uses the `messages` example, which CI builds and runs on Linux, macOS and Windows. Its IDL is in [examples/native-values/messages.idl](../../examples/native-values/messages.idl) and its module manifest is [examples/native-values/module.yaml](../../examples/native-values/module.yaml).

### 🛠️ 1. Generate the Code

Generate the Dart bundle. If your provider is written in C++, also generate the C++ bundle.

💻 **Shell · Generate the Dart and C++ Code**

```bash
uv run --locked polyglue generate --config examples/native-values/module.yaml --target dart --output build/messages/bundle
uv run --locked polyglue generate --config examples/native-values/module.yaml --target cpp --output build/messages/cpp
```

The Dart bundle contains:

| Path | What it is |
| --- | --- |
| `dart/` | The Dart package. Its entry file is named after the package, so import `package:messages/messages.dart`. Its pubspec version is `module.version`, and an unversioned module has none. |
| `dart-support/` | The `polyglue_support` package with the Dart runtime, versioned like the PolyGlue generator. The generated package depends on it with a path dependency. In a project, only one module writes it and every package uses that copy. |
| `messages-dart.cpp` | The FFI adapter. Compile it into your native library. |
| `messages.h` | The shared C interface of the module. |
| `support/` | The PolyGlue runtime as a CMake project. |
| `polyglue-manifest.json`, `polyglue-abi.json` | Records of what was generated. You do not edit them. |

The package name defaults to the module name in snake_case. To choose another name, set it in `module.yaml`. See [configuration](../configuration.md).

📄 **YAML · Name the Dart Package**

```yaml
targets:
  dart:
    package: messages_bindings
```

### 🛠️ 2. Build the Native Library

Add the runtime and the Dart support to your CMake project. Then build one shared library that holds your provider code and `messages-dart.cpp`. This is the pattern from [examples/dart/CMakeLists.txt](../../examples/dart/CMakeLists.txt).

🛠️ **CMake · Add the Generated Code to the Native Build**

```cmake
add_subdirectory("${POLYGLUE_DART_BUNDLE}/support" support)
include("${POLYGLUE_DART_BUNDLE}/support/dart/dart-target.cmake")

add_library(messages-dart SHARED store-provider.cpp "${POLYGLUE_DART_BUNDLE}/messages-dart.cpp")
target_include_directories(messages-dart PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_DART_BUNDLE}")
target_link_libraries(messages-dart PRIVATE polyglue::dart)
set_target_properties(messages-dart PROPERTIES OUTPUT_NAME messages_native)
if(APPLE)
    set_target_properties(messages-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER com.example.messages)
endif()
```

Pass the two bundle folders when you configure. You need CMake and a C++20 compiler.

💻 **Shell · Build the Native Code With CMake**

```bash
cmake -S my-native -B build/messages/native -DPOLYGLUE_DART_BUNDLE="$PWD/build/messages/bundle" -DPOLYGLUE_CPP_BUNDLE="$PWD/build/messages/cpp" -DCMAKE_BUILD_TYPE=Release
cmake --build build/messages/native --config Release --parallel
```

The result is the app binary: `messages_native.framework` on macOS, `libmessages_native.so` on Linux and `messages_native.dll` on Windows.

### 🛠️ 3. Add the Package and Load the Library

Add the generated package to your app as a path dependency. It brings the `polyglue_support` package with it.

📄 **YAML · Add the Generated Package to Your App**

```yaml
dependencies:
  messages:
    path: ../bundle/dart
```

The app needs no setup code. Every module of the app compiles into one app binary, named once in the module or project YAML (`binary`, by default the module name with `_native`). The support package opens it on the first PolyGlue call of each isolate, by its file name from the library search path:

| Platform | File |
| --- | --- |
| Android and Linux | `lib<binary>.so` |
| Windows | `<binary>.dll` |
| iOS and macOS | `<binary>.framework/<binary>`, the framework Flutter makes of a plugin's native code |

Each module checks on its first call that the binary was compiled from the same IDL. A binary for another ABI or another IDL fails with a `PolyGlueError`. A missing binary fails with `PolyGlueStatus.missingBinary`, and the message names the file. PolyGlue records that failure and never tries again, so every later call fails the same way.

🎯 **Dart · Get the Store From Its Slot**

```dart
import 'package:messages/messages.dart';

final store = ServiceRegistry.get<Store>();
```

To fail early instead of at the first call, open the binary when the app starts:

🎯 **Dart · Load the WebAssembly Module on the Web**

```dart
await PolyGlue.load();
```

When an isolate is done, `await PolyGlue.close()` clears the services it set, releases the native references the isolate still holds, waits for the other languages to release the Dart objects they hold and detaches the isolate. A language with a garbage collector releases them when its collector runs. A later call on that isolate fails with `PolyGlueStatus.closedContext`. If an isolate ends without calling it, as in a Flutter hot restart, PolyGlue clears its services and observations when the isolate's group shuts down, and callers of its running async operations and readers of its streams receive `PolyGlueStatus.closedContext`. An isolate from `Isolate.spawn` or `Isolate.run` shares its group with the isolate that started it, so call `await PolyGlue.close()` there. The objects you get from calls need no closing, because the garbage collector frees them.

The full commands that CI runs, including `dart pub get` and an AOT build with `dart compile exe`, are in the Values step of [.github/workflows/dart.yml](../../.github/workflows/dart.yml).

## 🧩 Implement and Call an Interface

The `messages` example has one interface. Here is the IDL.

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

### 🧩 Dart Calls a C++ Implementation

An interface marked `+cpp` is implemented in C++, and Dart calls its static operations on the type itself. This comes from [examples/greetings](../../examples/greetings).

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

In Dart, call the factory and use the object. This comes from [greetings_check.dart](../../examples/greetings/dart/greetings_check.dart).

🎯 **Dart · Create a Greeter and Greet Someone**

```dart
final greeter = Greeter.create('Hello');
print(greeter.greet('Ana').text);
```

### 🧩 C++ Calls a Dart Implementation

Implement the generated Dart interface. This comes from [checking_store.dart](../../examples/dart/values/checking_store.dart).

🎯 **Dart · Implement the Store in Dart**

```dart
import 'dart:convert';
import 'dart:typed_data';

import 'package:messages/messages.dart';

final class CheckingStore implements Store {
  @override
  Packet echo(Packet input) => input;

  @override
  String text(String input) => input;

  @override
  Uint8List binary(Uint8List input) => input;

  @override
  BigInt length(String input) => BigInt.from(utf8.encode(input).length);
}
```

Set it as the service. Then call a native function of your own in the app binary and pass it `PolyGlue.attachment`, the attachment of this isolate. `PolyGlue.library` is the app binary itself, opened by the same rule, so your own exports need no second loading rule.

🎯 **Dart · Ask Native Code to Check the Dart Store**

```dart
import 'dart:ffi';

import 'package:messages/messages.dart';

typedef _AttachedNative = Uint32 Function(Pointer<DartAttachment>);
typedef _AttachedCall = int Function(Pointer<DartAttachment>);

final verify = PolyGlue.library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_verify');
ServiceRegistry.set<Store>(CheckingStore());
final status = verify(PolyGlue.attachment);
```

The native function opens a `polyglue::dart::Entry` with the attachment and then uses the service through the normal C++ API. This comes from [values-fixture.cpp](../../examples/dart/values/values-fixture.cpp) and [values-interop.cpp](../../examples/native-values/values-interop.cpp).

🟦 **C++ · Call the Dart Store From Native Code**

```cpp
#include <polyglue/dart-entry.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status.hpp>
#include <polyglue/status-guard.hpp>

#include "messages.hpp"

class StoreCheck {
   public:
    static polyglue::Status verify(polyglue::dart::Attachment* attachment) {
        const polyglue::dart::Entry entry(attachment);
        return polyglue::StatusGuard::run([] { return polyglue::ServiceRegistry::get<messages::Store>()->text("hello") == "hello" ? polyglue::Status::Ok : polyglue::Status::InternalError; });
    }
};

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(polyglue::dart::Attachment* attachment) {
    return StoreCheck::verify(attachment);
}
```

If the Dart implementation throws, C++ receives a `polyglue::RuntimeError`. A thrown `PolyGlueError` keeps its status. Any other exception becomes `PolyGlueStatus.providerFailed`. The exception's `toString()` becomes the safe message the caller receives. A failed call throws `PolyGlueError` whose `details` hold the failing operation, the phase and the safe message the other side published.

### 🧵 Isolates

PolyGlue respects Dart isolates. These rules come from [interop_check.dart](../../examples/dart/interop_check.dart).

- Each isolate attaches to the app binary on its own first call. The services it sets belong to its own attachment.
- A Dart provider runs only on its own isolate thread. A call during an FFI call that the isolate started runs inline. Flutter keeps its main isolate on the main thread of the app, so native code on that thread runs Dart at once too.
- A call from another native thread waits while the isolate runs it on its event loop, then receives the result or the failure, like a call in any other language. A call that arrives after the isolate ended fails with `PolyGlueStatus.closedContext`.
- An isolate can call a Dart implementation of another isolate and pass it a callback. While it waits for the result, it still answers the synchronous calls that arrive for it.
- Never hold the isolate inside your own native code that waits for a worker thread that calls the isolate, because that worker waits for the isolate.
- Async results come back on the isolate that made the call.
- A worker isolate can use PolyGlue too. Use the services and call `await PolyGlue.close()` inside that isolate, for example inside `Isolate.run`.

## 🗂️ Set and Use Services

Every interface has one service slot for the whole app. Each module has a `ServiceRegistry` with static methods that reach its slots. Set your implementation so other layers can use it, and get services that other layers set.

🎯 **Dart · Set the Store and Use It**

```dart
ServiceRegistry.set<Store>(CheckingStore());

final store = ServiceRegistry.get<Store>();
final reply = store.text('hello');
```

`get` returns an object that reaches the implementation in the slot at the time of each call, in whatever language it lives. A call made while the slot is empty throws `PolyGlueError` with the status `PolyGlueStatus.missingService`. The last set wins, `clear<T>()` empties the slot and never brings back an earlier implementation, and `contains<T>()` tells you whether the slot holds an implementation right now.

After the data of your implementation changes, call `notify<T>()`. `observe<T>()` returns a `Stream<void>`. It emits once when you start listening and again after every set, clear and notify.

🎯 **Dart · Print Whether the Store Is Set After Each Change**

```dart
final subscription = ServiceRegistry.observe<Store>().listen((_) {
  print(ServiceRegistry.contains<Store>());
});
```

Other languages call a Dart implementation from any thread. A call from another thread waits while the isolate runs the implementation on its event loop. Before the isolate ends, cancel your subscriptions and call `await PolyGlue.close()`. It clears the slots Dart set, closes Dart's observations and detaches the isolate. The full example is [interop_check.dart](../../examples/dart/interop_check.dart). [Call code across languages](../cross-layer-calls.md#-service-slots) implements and uses a media player.

## ✏️ Named Implementations

Name your Dart class in the IDL, and PolyGlue creates it the first time native code calls the service. You never call `set` for it.

📄 **IDL · Name the Dart Palette**

```idl
@dart.implementation("DartPalette")
interface Palette +dart {
    created(): int32;
}
```

📄 **YAML · Name the File That Defines the Palette**

```yaml
targets:
  dart:
    implementations: lib/studio_implementations.dart
```

🎯 **Dart · Implement the Palette**

```dart
import 'package:studio/studio.dart';

final class DartPalette implements Palette {
  DartPalette() {
    count++;
  }

  static int count = 0;

  @override
  int created() => count;
}
```

🟦 **C++ · Call the Palette Before Any Dart Code Runs**

```cpp
auto created = polyglue::ServiceRegistry::get<app::studio::Palette>()->created();
```

The path is relative to the module YAML and names a library in the `lib` folder of your app package. The generated package depends on your app package, and your app depends on the generated package, which Dart allows. The class needs a constructor without arguments.

When an isolate first uses the module, it offers the class. The first native call through the empty slot picks the first isolate that offered it, and PolyGlue builds the class on that isolate at the first call that reaches it. As with every Dart implementation, a call from another thread waits while that isolate runs it. When C++ returns the created class to Dart, Dart gets the same object.

- ⏳ **Before any isolate uses the module**, a call fails with `NotReady` and a message that names the class and the module.
- 💥 **A constructor that throws** fails the call with `ProviderFailed` and its message, and the class is not created again on that isolate.
- 🔁 **When the isolate closes.** `await PolyGlue.close()` clears the service it created, and the next call creates the class again on an isolate that still uses the module.

On Dart Web, the module offers the class on its first use after `PolyGlue.load()`, through the same WebAssembly instance as JavaScript, so an interface cannot name both a Dart and a JavaScript class there. [studio_check.dart](../../examples/dart/studio/studio_check.dart) checks the creation on a worker isolate, the second creation after the worker closes and a failing constructor.

## 🐦 Flutter

A Flutter app uses a generated plugin. The plugin exports the Dart package of your module, so the types and the calls are the ones this page shows. It also adds your native library to the app.

### 1. Declare the Plugin

Add a `flutter` block next to the `dart` block:

📄 **YAML · Generate a Flutter Plugin**

```yaml
module:
  name: shop
sources:
  - shop.idl
targets:
  dart: {}
  flutter: {}
```

The command `polyglue generate` writes the plugin `shop_flutter` to `generated/flutter/flutter`. The setting `targets.flutter.package` chooses another name. The folder `generated/flutter/flutter-support` holds the support plugin `polyglue_flutter`. An app with several modules has one support plugin, and every generated plugin depends on it.

### 2. Add It to the App

📄 **YAML · Use the Plugin in the Pubspec of the App**

```yaml
dependencies:
  flutter:
    sdk: flutter
  shop_flutter:
    path: ../shop/generated/flutter/flutter
hooks:
  user_defines:
    polyglue_flutter:
      binaries: native
```

The `binaries` setting names the folder that holds your built native libraries, relative to the pubspec. When you leave it out, the plugin bundles nothing, and your own Gradle or Xcode build adds the library.

### 3. Build the Native Library

Build the app binary with your own toolchain and put each file in its place. The name comes from the [`binary` setting](../configuration.md), here `shop_native`:

| Platform | File in the `binaries` Folder |
| --- | --- |
| Android | `android/<architecture>/libshop_native.so` |
| iOS device | `ios/iphoneos/arm64/libshop_native.dylib` |
| iOS simulator | `ios/iphonesimulator/<architecture>/libshop_native.dylib` |
| Linux | `linux/<architecture>/libshop_native.so` |
| macOS | `macos/<architecture>/libshop_native.dylib` |
| Windows | `windows/<architecture>/shop_native.dll` |

The architecture is `arm`, `arm64` or `x64`. A missing file stops the Flutter build with a message that names it. Flutter makes a framework of the library on iOS and macOS, such as `shop_native.framework`.

### 4. Call It

💙 **Dart · Use a Cart in a Flutter App**

```dart
import 'package:shop_flutter/shop_flutter.dart';

final cart = Cart.create();
cart.add(Product('apple', 'Apple', BigInt.from(120)), 3);
```

The app reaches its own exports of the same library through `PolyGlue.library`, as in [main.dart](../../examples/flutter/login/lib/main.dart).

### Add Kotlin or Java on Android

Declare a `kotlin` or `java` block in the same module, and the support plugin compiles the generated Kotlin and Java in your app. Your own Kotlin code in the Android app then sees every generated type. The plugin also opens the native library before your Dart code runs, so you write no loading code.

📄 **YAML · Use Dart and Kotlin in One Flutter App**

```yaml
targets:
  dart: {}
  flutter: {}
  kotlin: {}
```

The app needs the Android version the generated Kotlin needs. Set `minSdk = 26` in `android/app/build.gradle.kts`, or set [`targets.kotlin.min_sdk`](../configuration.md) to a lower level when your module has no dates.

🤖 **Kotlin · Set a Player From the Android App**

```kotlin
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import playback.PlaybackOwner
import playback.set
import polyglue.support.kotlin.ServiceRegistry

class MainActivity : FlutterActivity() {
    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        ServiceRegistry.set(PlaybackOwner::class, KotlinPlaybackOwner())
    }
}
```

On iOS and macOS, compile your Swift code into the native library, as the [audio example](../../examples/flutter/audio/README.md) does.

### Run on the Web

Set `targets.dart.web` to `true` and declare a `wasm` block. Put the files that [Dart Web](#-dart-web) needs in the `web` folder of your app: the binary, its loader, the JavaScript module of each module and the `support/wasm` folder. Flutter serves them next to the page.

### Several Flutter Engines

Each engine runs its own isolate, and the services an isolate sets belong to it. When an engine ends, only its own services are cleared, and the other engines keep working. Kotlin, Swift and other engines can call your Dart implementation on the main thread at any time, also while no Dart code runs.

### Flutter Examples

Two Flutter apps run in CI on macOS, on an iOS simulator and on an Android emulator, and the login app also runs on Linux and Windows. A third app runs in Chromium on Flutter Web. All three use their generated plugins.

- [examples/flutter/login](../../examples/flutter/login/README.md) shows a sign-in form. It calls the generated `LoginService`, and a C++ provider sends the request to an HTTP API.
- [examples/flutter/journal](../../examples/flutter/journal/README.md) runs the Dart Web journal checks in a Flutter Web app. It calls `await PolyGlue.load()` before `runApp`, and its `web` folder holds the app binary and the JavaScript module of each module.
- [examples/flutter/audio](../../examples/flutter/audio/README.md) shows a player. Dart calls the generated `AudioPlayer`. Kotlin provides it with `MediaPlayer` on Android, and Swift provides it with `AVAudioPlayer` on Apple platforms. On Android and iOS it also starts and ends a second Flutter engine.

Run an example from the repository root with `sh examples/flutter/login/check.sh`. Each README lists the Flutter version and the iOS and Android options.

## 🌐 Dart Web

Set `targets.dart.web: true` and the package also gets a Web implementation. It reaches the same WASM core as JavaScript through the generated JavaScript bundle, so Dart Web, JavaScript and C++ share one instance and one set of service slots. The package entry picks the native or the Web files through conditional exports, so a library that uses only the generated API compiles for both. `int64` and `uint64` stay `BigInt` and never pass through a JavaScript `Number`. Lists, sets and maps keep the Dart Native types, such as `List<Entry>`, `Int32List` and `Map<String, BigInt>`, and cross as JavaScript arrays, typed arrays, `Set` and `Map` values. Dates, timestamps, durations and uuid values keep `PolyGlueDate`, `PolyGlueTimestamp`, `PolyGlueDuration` and `PolyGlueUuid`, business results keep `Result` and `VoidResult`, variants keep their sealed case classes, and generic instances and `specialize` aliases keep their names, such as `BoxInt32`. A `PolyGlueData` wraps the JavaScript one, so buffers never copy their bytes. A `CancellationToken` crosses as an `AbortSignal`, so a call with a token that is already cancelled fails with `PolyGlueStatus.cancelled` before the implementation runs, as in JavaScript. A Dart function crosses as a JavaScript function, a Dart implementation calls the callbacks it receives as Dart functions, and a stream a call returns is a Dart `Stream` that cancels the native stream when you cancel its subscription. A stream a Dart implementation returns crosses as a JavaScript async iterable that takes one item at a time, so the Dart stream pauses with its reader. Interface inheritance works as on native platforms: a reference C++ returns as a base becomes the most derived interface its implementation advertises, so `is` and `as` reach it. A Dart object passed as a base interface reaches native code as that base, as a JavaScript object does. A module can import the types of another module: generate them from one project file, so the shared support lists every Dart Web module, and serve each module's JavaScript file next to the binary. Set `targets.wasm.module` of an imported module to `./<module>.mjs` so the JavaScript files find each other in that folder.

📄 **YAML · Declare the Journal for the Web**

```yaml
targets:
  cpp: {namespace: app::journal}
  wasm: {}
  dart: {package: journal, web: true}
```

Generate the `wasm` and `cpp` bundles too and build the WASM module as the [JavaScript guide](javascript.md) shows. Serve the generated JavaScript folder with the app binary, such as `journal_native.wasm` and its loader `journal_native.mjs`, in the same folder.

On the Web, call `await PolyGlue.load()` once when the app starts. It imports the generated JavaScript module of every Dart Web module next to the binary and calls the JavaScript `PolyGlue.load`, so Dart Web and JavaScript share one instance. A relative `wasm` location resolves against the page, and the default is the binary next to the page. Loading the same binary again, from Dart or JavaScript, returns the same instance, and another location fails with `invalidState`. A call before the load fails with `notReady` and names the module. Everything else is the same API as Dart Native, so `dart analyze` checks Web code against the same signatures.

🎯 **Dart · Load the Module and Write in the Journal**

```dart
await PolyGlue.load(wasm: Uri.parse('journal_native.wasm'));
final journal = Journal.create('Ana');
```

The JavaScript names must match the Dart names, which the default naming does. A Dart implementation that throws a `PolyGlueError` keeps its status, and any other exception reaches the caller as `providerFailed`. [examples/dart/web](../../examples/dart/web) runs one library of checks compiled with `dart compile js` in Chromium. It covers records with 64-bit extremes, enums, flags, a static factory, a Dart listener that C++ calls, an async result and a service set from JavaScript and read from Dart, then set from Dart and read from JavaScript.

## 🔢 Types

| IDL | Dart |
| --- | --- |
| `bool` | `bool` |
| `int8`, `int16`, `int32`, `uint8`, `uint16`, `uint32` | `int`, range checked |
| `int64`, `uint64` | `BigInt`, range checked |
| `float32`, `float64` | `double` |
| `string` | `String` |
| `bytes` | `Uint8List` |
| `record` | `final class` with `==` and `hashCode` |
| `enum` | Dart `enum` with `rawValue` |
| `flags` | `final class` with `bits` and `\|`, `&`, `^`, `~` |
| `optional<T>` | `T?` |
| `array<bool>` | `List<bool>` |
| `array<int8>` up to `array<uint32>` | `Int8List`, `Int16List`, `Int32List`, `Uint8List`, `Uint16List`, `Uint32List` |
| `array<int64>`, `array<uint64>` | `List<BigInt>` |
| `array<float32>`, `array<float64>` | `Float32List`, `Float64List` |
| `list<T>` of scalars | `List<bool>`, `List<int>`, `List<BigInt>` or `List<double>` |
| `list<string>`, `list<bytes>` | `List<String>`, `List<Uint8List>` |
| `list<E>` of an enum or flags | `List<E>` |
| `list<T>` of records, variants, optionals or lists | `List<T>`, read-only |
| `variant` | `sealed class` with one `final class` per case |
| `set<K>` | `Set<K>`, read-only |
| `map<K, V>` | `Map<K, V>`, read-only |
| `date` | `PolyGlueDate` |
| `timestamp` | `PolyGlueTimestamp` |
| `duration` | `PolyGlueDuration` |
| `uuid` | `PolyGlueUuid`, with `parse` for the canonical text form, which throws a `FormatException` for any other spelling |
| `Result<T, E>` | `Result<T, E>` |
| `Result<void, E>` | `VoidResult<E>` |
| `async` operation returning `T` | `Future<T>` |
| `void` | `void` |

A value outside the range of its IDL type throws a `RangeError`. A finite `double` too large for `float32` also throws a `RangeError`. Other values are rounded to the nearest `float32`.

### 📐 Integer Profile

By default, `int64` and `uint64` are `BigInt`, so the API is the same on every platform, the web included. A package that only runs on native platforms can map `int64` to `int` instead:

📄 **YAML · Use Dart Integers for 64-Bit Numbers**

```yaml
targets:
  dart:
    integer_profile: native
```

With `native`, `int64` fields, parameters, results and constants are `int`, `array<int64>` is an `Int64List` and `list<int64>` is a `List<int>`. `uint64` stays `BigInt`, because a Dart `int` cannot hold values above `9223372036854775807`. The `native` profile cannot be combined with `web: true`.

🎯 **Dart · Count Steps Beyond 2^53**

```dart
final pedometer = Pedometer.create();
const steps = 9007199254740993;

print(pedometer.add(steps) == steps);
print(pedometer.serial());
```

This comes from [pedometer_check.dart](../../examples/dart/pedometer/pedometer_check.dart), which CI runs with the JIT and as a compiled executable.

## ✨ Features

### 📦 Records and Field Defaults

A record becomes an immutable Dart class. Fields without a default are positional arguments, and fields with a default or an `optional` type are named arguments.

📄 **IDL · Describe a Profile With Default Values**

```idl
record Profile {
    name: string;
    retries: int32 = 3;
    limit: uint64 = 100;
    nickname: optional<string>;
}
```

🎯 **Dart · Create a Basic and a Custom Profile**

```dart
final basic = Profile('Ana');
final custom = Profile('Ana', retries: 5, limit: FieldValue(BigInt.from(500)), nickname: 'ana');
```

Dart needs constant parameter defaults, so a field whose default is a `BigInt`, an array or a list takes a `FieldValue`. The record field itself still has the plain type, here `BigInt`.

### 🔤 Text and Bytes

`string` becomes `String` and `bytes` becomes `Uint8List`.

📄 **IDL · Describe a Store That Echoes Text and Bytes**

```idl
interface Store {
    echo(text: string): string;
    copy(data: bytes): bytes;
}
```

🎯 **Dart · Send Text and Bytes and Get Them Back**

```dart
final text = store.echo('Olá 💡');
final data = store.copy(Uint8List.fromList([0, 255]));
```

Bytes are copied in both directions, so changing your list later does not change the call. A `String` with an unpaired surrogate fails with `PolyGlueError` status `PolyGlueStatus.invalidArgument`.

### 🏷️ Enums

An IDL enum becomes a Dart `enum` that keeps the declared values.

📄 **IDL · Describe Whether Someone Is Busy or Idle**

```idl
enum Availability {
    Idle = 0,
    Busy = 1,
}
```

🎯 **Dart · Pick an Availability and Read It From a Number**

```dart
final availability = Availability.busy;
final raw = availability.rawValue;
final parsed = Availability.fromRawValue(0);
```

`fromRawValue` throws `PolyGlueError` status `PolyGlueStatus.invalidArgument` for an unknown value.

### 🚩 Flags

A flags type becomes an immutable class that you combine with bit operators.

📄 **IDL · Describe Read and Write Sharing Rights**

```idl
flags Sharing {
    Read = 1,
    Write = 2,
}
```

🎯 **Dart · Combine Sharing Rights and Check One**

```dart
final sharing = Sharing.read | Sharing.write;
final canWrite = (sharing & Sharing.write) == Sharing.write;
final empty = Sharing.fromBits(0);
```

`fromBits` throws `PolyGlueError` status `PolyGlueStatus.invalidArgument` for bits that the IDL does not declare.

### ❔ Optionals

`optional<T>` becomes a nullable Dart type.

📄 **IDL · Describe a Store That May Find a Number**

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

🎯 **Dart · Look Up a Missing and a Present Key**

```dart
final missing = store.find(null);
final found = store.find('key');
```

`null` and an empty value stay different. An empty string is not `null`.

### 📋 Arrays

An `array` of numbers becomes a typed-data list. Arrays of `bool` and 64-bit integers use `List<bool>` and `List<BigInt>`.

📄 **IDL · Describe a Store That Sums Numbers**

```idl
interface Store {
    sum(values: array<int32>): array<int32>;
}
```

🎯 **Dart · Send Numbers and Get the Sums**

```dart
final result = store.sum(Int32List.fromList([1, 2, 3]));
```

Calls copy arrays across FFI. Arrays inside records are independent snapshots that you cannot modify.

### 📋 Lists

A `list` becomes a Dart `List`. Lists of scalars, `string` and `bytes` are available.

📄 **IDL · Describe a Store That Echoes a List of Names**

```idl
interface Store {
    echo(values: list<string>): list<string>;
}
```

🎯 **Dart · Send a List of Names**

```dart
final names = store.echo(['first', '', 'first']);
```

Lists keep order, duplicates and empty elements. Returned lists are read-only snapshots.

Lists of enums and flags work the same way. Each element goes through the type's own `fromRawValue` or `fromBits`, so a value the IDL does not declare fails with a `PolyGlueError`. This comes from [lists_check.dart](../../examples/dart/lists/lists_check.dart).

📄 **IDL · Describe a Catalog of Availabilities and Sharing Rights**

```idl
interface Catalog +cpp {
    static create(): Catalog;
    availabilities(input: list<Availability>): list<Availability>;
    grants(input: list<Sharing>): list<Sharing>;
}
```

🎯 **Dart · Send Lists of Availabilities and Sharing Rights**

```dart
final catalog = Catalog.create();
final availabilities = catalog.availabilities([Availability.busy, Availability.idle]);
final grants = catalog.grants([Sharing.read, Sharing.read | Sharing.write]);
```

Lists of records, variants, optionals and other lists work too. Each list crosses as one packed value, and every element goes through its own record or variant conversion. This comes from [studio_check.dart](../../examples/dart/studio/studio_check.dart).

📄 **IDL · Describe a Weighted Tag**

```idl
record Tag {
    label: string;
    weight: int32;
}

interface Studio +cpp {
    static create(): Studio;
    reverse(tags: list<Tag>): list<Tag>;
}
```

🎯 **Dart · Reverse a List of Tags**

```dart
final studio = Studio.create();
final tags = studio.reverse([Tag('one', 1), Tag('two', 2)]);
```

A `list<optional<Tag>>` keeps its absent elements as `null`. A list of interface references, a list of records that hold them and a map whose values hold them cross the same way, in both directions. Dart passes the implementations it owns and receives references to any interface, and an implementation can return a reference it received, even several times, and keep using it.

### 🔀 Variants

A variant becomes a `sealed class`. Each case is a `final class` named after the variant and the case, with its payload in `value`, so a `switch` over the cases is exhaustive.

📄 **IDL · Describe a Shape That Is a Circle or a Label**

```idl
variant Shape {
    Circle: Tag;
    Label: string;
    Ratio: float64;
    Empty;
}
```

🎯 **Dart · Describe a Shape in Words**

```dart
final text = switch (shape) {
  ShapeCircle(value: final tag) => 'circle ${tag.label}',
  ShapeLabel(value: final label) => 'label $label',
  ShapeRatio(value: final ratio) => 'ratio $ratio',
  ShapeEmpty() => 'empty',
};
```

### 🗺️ Sets and Maps

`set<K>` becomes a read-only `Set<K>` and `map<K, V>` a read-only `Map<K, V>`. Keys are booleans, integers, strings and enums, so Dart equality never merges or splits two keys. A set or map that native code sends with a repeated key fails with `PolyGlueStatus.invalidDescriptor`.

📄 **IDL · Describe a Pantry That Groups Words by Count**

```idl
interface Pantry +cpp {
    static create(): Pantry;
    invert(counts: map<string, int32>): map<int32, set<string>>;
}
```

🎯 **Dart · Group Words by How Often They Appear**

```dart
final pantry = Pantry.create();
final words = pantry.invert({'a': 1, 'b': 2, 'c': 1});
print(words[1]); // {a, c}
```

### 📅 Dates and Times

`date`, `timestamp` and `duration` become small exact classes, because Dart's `DateTime` and `Duration` cannot hold every value.

- `PolyGlueDate` is a calendar date from year 1 to 9999. Build it with `PolyGlueDate(2026, 12, 1)` or `PolyGlueDate.fromDaysSinceEpoch(days)`. A date that is not in the calendar throws an `ArgumentError`.
- `PolyGlueTimestamp` counts UTC microseconds since 1970 as a `BigInt`. `fromDateTime` and `toDateTime` convert to and from `DateTime`, and `toDateTime` throws a `RangeError` when `DateTime` cannot hold the instant.
- `PolyGlueDuration` counts nanoseconds as a `BigInt`. `fromDuration` converts a Dart `Duration`, and `toDuration` throws an `ArgumentError` for a duration finer than a microsecond instead of rounding it.

🎯 **Dart · Find the Next Day and a Later Time**

```dart
final next = studio.nextDay(PolyGlueDate(1999, 12, 31));
final later = studio.later(PolyGlueTimestamp.fromDateTime(DateTime.utc(2026, 12, 1)), PolyGlueDuration.fromDuration(const Duration(days: 1)));
```

### 📌 Constants

A public constant becomes a top-level declaration in camelCase, exported from the package. A value Dart can evaluate at compile time is `const`. A `BigInt`, `bytes`, an array or a list of `BigInt` is `final` over an unmodifiable value, so nobody can change it. An optional constant has a nullable type, such as `int?`. This comes from [constants_check.dart](../../examples/dart/constants/constants_check.dart).

📄 **IDL · Describe a Size Limit, a Large Number and Levels**

```idl
const MaxItems: uint32 = 128;
const Largest: uint64 = 18446744073709551615;
const Levels: list<Level> = [Level.Low, Level.High];
const Weights: array<float64> = [0.5, -0.0, 1e308];
const Retries: optional<int32> = 3;
const Magic: bytes = [80, 71, 0, 255];
```

🎯 **Dart · Use the Size Limit, the Large Number and the Levels**

```dart
const int maxItems = 128;
final BigInt largest = BigInt.parse('18446744073709551615');
const List<Level> levels = [Level.low, Level.high];
final Float64List weights = Float64List.fromList([0.5, -0.0, 1e+308]).asUnmodifiableView();
const int? retries = 3;
final Uint8List magic = Uint8List.fromList([80, 71, 0, 255]).asUnmodifiableView();
```

Every value is exact: 64-bit integers keep their full range as `BigInt`, and floats keep their bits, including `-0.0`. A constant named like a Dart keyword, such as `Late`, fails at generation time until `@dart.name` renames it.

### 🧪 Generic Records

Dart has no generic records, so each concrete use of a generic record becomes its own class, named from the record and its arguments. `Box<int32>` becomes `BoxInt32`. A `specialize` name becomes a `typedef`.

📄 **IDL · Describe a Box That Holds Any Kind of Item**

```idl
record Box<T> { item: T; count: int32; }
specialize Box<string> as TextBox;

interface Warehouse +cpp {
    static create(): Warehouse;
    fill(box: Box<int32>): Box<int32>;
}
```

🎯 **Dart · Fill a Box With a Number and One With a Word**

```dart
final box = BoxInt32(7, 1);
final TextBox label = BoxString('shelf', 2);
```

### 📥 Several Modules

A module can use the records, enums, flags and interfaces of another module. Give the imported module an include prefix for its C header.

📄 **YAML · Name the Shelf Package**

```yaml
targets:
  dart:
    package: app_shelf
    include_prefix: app/shelf
```

Generate both modules, for example from a `polyglue.yaml` project file. The importing package depends on the imported package with a path dependency. Every package of the project shares one `polyglue_support` package. It is written once, in the Dart output of the first module by name that imports nothing, so an app that uses several packages needs no `dependency_overrides`. The paths come from each module's configured Dart output, so generate the imported module there. Dart resolves one package per name, so a module generated on its own needs dependencies that share one `polyglue_support` package. Dependencies that reach different ones fail with `DART_SUPPORT`, and generating them from one project file fixes that.

Build one app binary with the support runtime once and the `<module>-dart.cpp` file of every module. Each module checks its contract on its first call, and the importing module also checks every module it imports. Both packages export a `ServiceRegistry` class, so import one of them with a prefix.

🎯 **Dart · Use a Desk From Two Modules**

```dart
import 'package:app_bookclub/app_bookclub.dart';
import 'package:app_shelf/app_shelf.dart' as shelf;

final desk = Desk.create();
final loan = desk.lend(Loan(shelf.Book('Dune', 412), shelf.Genre.novel, shelf.Mark.signed, []));
```

The complete example is [examples/dart/linked](../../examples/dart/linked).

### 🔌 Interfaces

An interface that Dart may implement becomes an `abstract interface class`. Implement it in Dart and set it with `ServiceRegistry.set`, or get the current implementation with `ServiceRegistry.get`.

📄 **IDL · Describe a Store You Can Reset**

```idl
interface Store {
    reset(): void;
}
```

🎯 **Dart · Implement the Store Locally**

```dart
final class LocalStore implements Store {
  @override
  void reset() {}
}

ServiceRegistry.set<Store>(LocalStore());
ServiceRegistry.get<Store>().reset();
```

Call `await PolyGlue.close()` when the isolate is done.

### 📞 Factories and Listeners

Markers after the interface name say which languages implement it. A `+cpp` interface is implemented in C++, and Dart only calls it. Its static operations are the normal way to get one, with no service slot. This comes from [greetings_check.dart](../../examples/greetings/dart/greetings_check.dart).

📄 **IDL · Describe a Greeter With a Listener**

```idl
interface Greeter +cpp {
    static create(prefix: string): Greeter;
    greet(name: string): Greeting;
    announce(listener: GreetingListener, name: string): int32;
}

interface GreetingListener +cpp +dart {
    onGreeting(greeting: Greeting): void;
}
```

🎯 **Dart · Greet Someone and Announce It to a Listener**

```dart
final greeter = Greeter.create('Hello');
print(greeter.greet('Ana').text);
greeter.announce(DartGreetingListener(), 'Bia');
```

- A static operation is a static method on the type. It calls native code through the app binary, which PolyGlue opens on the first call.
- An interface that Dart does not implement is an `abstract final class`, so only the generated proxy extends it. You do not need to release it. See [Release a native object now](#-release-a-native-object-now).
- Pass a Dart implementation of a `+dart` interface as an ordinary argument. It stays bound for that call, and C++ can call it back during the call.
- A Dart implementation can take and return interfaces. It receives a C++ object as its own reference, which the collector frees when the implementation drops it. Returning an object hands that reference to the caller, so do not use or release it afterwards. Dart also receives interfaces it may implement. On Dart Native, a reference to one of the isolate's own implementations returns that same Dart object, and on Dart Web it returns a reference that calls it.
- `ServiceRegistry.set` exists only for an interface that Dart may implement: one that names `+dart` or has no markers.
- An interface can also sit inside a record or an optional. Dart keeps the implementations in a record it passes bound until the call returns, and a record a call returns holds references that the collector frees. Dart reads only records whose interfaces are ones it calls.
- An async operation takes and returns interfaces directly. The implementations Dart passes stay bound until the `Future` completes. This comes from [mailbox_check.dart](../../examples/mailbox/dart/mailbox_check.dart).
- An interface with only static operations, such as `interface Checks +cpp { static verify(): int32; }`, is a class with static methods and no instances or service slot: `Checks.verify()`.

### ♻️ Release a Native Object Now

A reference to an object that another language implements, such as the `Greeter` above, holds that object alive. You do not need to free it. When Dart no longer uses the reference, the garbage collector finds it and frees the native object for you. This happens in native code during collection, so no Dart code runs on another thread.

Call `release()` only when the object holds something heavy, such as a camera, an open file or a network connection, and you want it freed now instead of whenever the collector runs. After `release()`:

- The native object is freed at once if nothing else holds it.
- A second `release()` does nothing.
- A call through the released reference fails with `PolyGlueStatus.staleHandle`.

This comes from [studio_check.dart](../../examples/dart/studio/studio_check.dart).

📄 **IDL · Describe a Studio That Reverses Tags**

```idl
interface Studio +cpp {
    static create(): Studio;
    reverse(tags: list<Tag>): list<Tag>;
}
```

🟦 **C++ · Define the Create Operation**

```cpp
std::shared_ptr<app::studio::Studio> app::studio::Studio::create() {
    return std::make_shared<CppStudio>();
}
```

🎯 **Dart · Release a Studio Right Away**

```dart
final studio = Studio.create();
studio.reverse([Tag('one', 1)]);

// The studio holds nothing heavy, so the collector frees it. Release frees it now.
studio.release();
```

`release()` exists only on interfaces that Dart calls and cannot implement. A Dart implementation is an ordinary Dart object, so Dart frees it like any other.

### ⏳ Async Operations

An `async` operation returns a `Future`.

📄 **IDL · Describe a Store That Loads Text Later**

```idl
interface Store {
    async load(id: int32): string;
}
```

🎯 **Dart · Load Text and Wait for It**

```dart
final text = await ServiceRegistry.get<Store>().load(7);
```

A `static async` operation of a C++ interface is a static method that returns a `Future`, so you call it without an instance. It works the same in Dart Web.

📄 **IDL · Describe a Darkroom That Develops Later**

```idl
interface Darkroom +cpp {
    static async expose(roll: string, seconds: int32): string;
}
```

🎯 **Dart · Develop a Roll and Wait for It**

```dart
final developed = await Darkroom.expose('portra', 8);
```

A static operation can return an interface with async operations that Dart only calls. `create()` returns a new C++ object, and `shared()` returns the one object the C++ code keeps.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🎯 **Dart · Fetch a Page With the Shared Client**

```dart
final response = await HttpClient.shared().fetch('https://example.com');
```

[courier_check.dart](../../examples/courier/dart/courier_check.dart) and the Dart Web checks in [journal_checks.dart](../../examples/dart/web/app/lib/journal_checks.dart) check `create()` and `shared()`.

Dart can also implement async operations. A Dart implementation returns a `Future`, and the result reaches the caller when the `Future` completes.

📄 **IDL · Describe a Warehouse Implemented in Dart**

```idl
interface Warehouse +dart {
    async fetch(name: string): Parcel;
    count(): int32;
}
```

🎯 **Dart · Implement the Warehouse**

```dart
final class DartWarehouse implements Warehouse {
  @override
  Future<Parcel> fetch(String name) async => Parcel(name, name.length);

  @override
  int count() => 0;
}

ServiceRegistry.set<Warehouse>(DartWarehouse());
```

- Another language may start an async operation from any thread. Native code queues it, and the isolate runs the Dart method on its event loop, so the isolate must keep running its event loop until the operation completes.
- A caller that cancels before the isolate starts the method gets `PolyGlueStatus.cancelled`, and the Dart method never runs. Once the method runs, it finishes, because a Dart `Future` cannot be stopped from outside. A method that stops early, for example because its `CancellationToken` was cancelled, throws `PolyGlueError(PolyGlueStatus.cancelled)`, and the operation ends as cancelled.
- A `PolyGlueError` the method throws reaches the caller with its status. Any other error becomes `PolyGlueStatus.providerFailed`.
- The synchronous methods of the same interface follow the usual rule: a call from another thread waits while the isolate runs the method.

This comes from [courier_check.dart](../../examples/courier/dart/courier_check.dart).

### 🧩 Pass a Dart Implementation to C++

Dart can pass its own implementation of an interface with async operations to C++ as an argument. Dart runs it on the isolate, so C++ must not block the isolate while it waits. Declare the C++ operation `async`, start the Dart operation during the call and wait for it on another thread. C++ can also return it, and Dart gets its own object back.

📄 **IDL · Describe a Pump That Feeds Through a Feeder**

```idl
interface Feeder +dart {
    async feed(grams: int32): int32;
}

interface Pump +cpp {
    async feedWith(feeder: Feeder, grams: int32): int32;
}
```

🟦 **C++ · Await the Dart Feeder on a Worker Thread**

```cpp
void feedWith(std::shared_ptr<Feeder> feeder, int32_t grams, polyglue::Completion<int32_t> completion) override {
    auto fed = feeder->feed(grams);

    workers.emplace_back([feeder = std::move(feeder), fed = std::move(fed), completion = std::move(completion)]() mutable {
        (void)completion.complete(fed.get());
    });
}
```

🎯 **Dart · Pass the Feeder**

```dart
final fed = await pump.feedWith(DartFeeder(), 5);
```

[inheritance_check.dart](../../examples/dart/inheritance/inheritance_check.dart) checks it.

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them. [inheritance_check.dart](../../examples/dart/inheritance/inheritance_check.dart) checks both directions.

📄 **IDL · Describe a Pump and a Feeder That Pass Dogs**

```idl
interface Pump +cpp {
    async pick(dogs: list<Dog>): optional<Dog>;
}

interface Feeder +dart {
    async adopt(dogs: list<Dog>): optional<Dog>;
}
```

🎯 **Dart · Pick the Last Dog**

```dart
final picked = await pump.pick([rex, ace]);
```

🎯 **Dart · Adopt the First Dog**

```dart
final class DartFeeder implements Feeder {
  @override
  Future<Dog?> adopt(List<Dog> dogs) async => dogs.isEmpty ? null : dogs.first;
}
```

### 📞 Callbacks

A `callback` becomes a Dart function type.

📄 **IDL · Describe a Packer That Reports Progress**

```idl
callback Progress(done: int32, total: int32): bool;

interface Packer +cpp {
    static create(): Packer;
    pack(count: int32, progress: Progress): int32;
    keep(@ownership("retained") progress: Progress): void;
}
```

🎯 **Dart · Pack Boxes While Checking the Progress**

```dart
final packer = Packer.create();
final packed = packer.pack(5, (done, total) => done < 3);
packer.keep((done, total) => done == total);
```

- Dart passes a function with any lifetime: `scoped`, `retained` or `one-shot`. Native code may call it from any thread, and a call from another thread waits while the isolate runs the function.
- A scoped function that native code keeps past its call is stale, and calling it fails with `PolyGlueStatus.staleHandle`. A one-shot function fails with `PolyGlueStatus.invalidState` on its second call.
- A Dart implementation receives a callback from another language as a Dart function. A scoped or one-shot function works only during the call, and a one-shot one fails with `PolyGlueStatus.invalidState` on its second call. A retained function keeps working after the call. Keep it as long as you need it, and the collector releases the native callback once nothing refers to the function.

🎯 **Dart · Keep a Bell to Ring Later**

```dart
final class DartRinger implements Ringer {
  Bell? kept;

  @override
  void keep(Bell bell) => kept = bell;
}
```

This comes from [journal_checks.dart](../../examples/dart/web/app/lib/journal_checks.dart), which also checks a one-shot bell.

#### 📚 Interfaces in Callbacks

A callback takes and returns interface references. A Dart function may keep a reference it receives after the call. This code comes from [examples/dart/web](../../examples/dart/web).

📄 **IDL · Describe Callbacks That Pass Shelves**

```idl
callback Inspect(shelf: Shelf): int32;

callback Fetch(label: string): Shelf;

interface Journal +cpp {
    inspect(inspect: Inspect): int32;
    fetchWith(fetch: Fetch): string;
}
```

🎯 **Dart · Inspect and Fetch Shelves**

```dart
final books = journal.inspect((Shelf shelf) => shelf is Bookcase ? shelf.books() : -1);
final label = journal.fetchWith((label) => journal.shelf());
```

🎯 **Dart · Read the Shelf a C++ Function Returns**

```dart
@override
String fetch(Fetch fetch) => fetch('pine').label();
```

#### ↩️ Returned Callbacks

An operation can return a callback. The caller owns the function, so it may keep it and call it later. This code comes from [examples/dart/web](../../examples/dart/web).

📄 **IDL · Describe a Ringer That Returns a Bell**

```idl
callback Bell(ring: int32): bool;

interface Ringer +dart {
    chime(limit: int32): Bell;
}
```

🎯 **Dart · Return a Bell Function**

```dart
@override
Bell chime(int limit) => (ring) => ring < limit;
```

🎯 **Dart · Ring the Returned Bell Later**

```dart
final pace = journal.pacer(2);
final rings = pace(1);
```

#### ❔ Optional Callbacks

A synchronous operation can take an optional callback as a nullable function type. Pass `null` for no callback. A present callback has the lifetime of its parameter. This code comes from [examples/dart/web](../../examples/dart/web).

📄 **IDL · Describe a Ringer That Takes an Optional Bell**

```idl
interface Ringer +dart {
    listen(rings: int32, bell: optional<Bell>): int32;
}
```

🎯 **Dart · Count the Rings an Optional Bell Answers**

```dart
@override
int listen(int rings, Bell? bell) => bell == null ? -1 : [for (var ring = 1; ring <= rings; ring++) ring].where(bell).length;
```

🎯 **Dart · Pass No Bell, Then One**

```dart
final quiet = journal.maybe(3, null);
final counted = journal.maybe(3, (ring) => ring != 2);
```

#### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Round and a Tower**

```idl
callback Bell(ring: int32): bool;
callback Round(rings: int32, bell: Bell): int32;
callback Tower(limit: int32): Bell;

interface Ringer +dart {
    round(rings: int32, round: Round): int32;
    tower(tower: Tower): string;
}
```

🎯 **Dart · Hand the Round a Bell**

```dart
@override
int round(int rings, Round round) => round(rings, (ring) => ring.isOdd);

@override
String tower(Tower tower) {
  final bell = tower(3);
  return '${bell(1)},${bell(3)}';
}
```

🎯 **Dart · Pass a Round and a Tower**

```dart
final answered = journal.round(3, (rings, bell) => [for (var ring = 1; ring <= rings; ring++) ring].where(bell).length);
final rang = journal.tower((limit) => (ring) => ring < limit);
```

#### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks when it crosses an operation. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe a Peal That Holds Bell Callbacks**

```idl
callback Bell(ring: int32): bool;

record Peal {
    name: string;
    bell: Bell;
    spare: optional<Bell>;
}

interface Ringer +dart {
    peal(limit: int32): Peal;
    hang(peal: Peal): bool;
    rehang(ring: int32): bool;
    bells(count: int32): list<Bell>;
    attempt(limit: int32): Result<Bell, Tone>;
}
```

🎯 **Dart · Return and Keep Bell Functions Inside Values**

```dart
@override
Peal peal(int limit) => Peal('dart', (ring) => ring < limit, spare: (ring) => ring == 1);

@override
bool hang(Peal peal) {
  hung = peal;
  return peal.bell(1);
}

@override
List<Bell> bells(int count) => [for (var limit = 1; limit <= count; limit++) (ring) => ring < limit];

@override
Result<Bell, Tone> attempt(int limit) => limit > 0 ? Result.success((ring) => ring < limit) : Result.failure(Tone.loud);
```

🎯 **Dart · Pass a Peal and Call the Callbacks a Value Holds**

```dart
journal.hang(Peal('dart', (ring) => ring < 3));
final peal = journal.peal(2);
final rings = peal.bell(1);
final bells = journal.bells(2);
final attempted = journal.attempt(2);
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Carillon and a Map of Bells**

```idl
variant Carillon {
    Steady: int32;
    Rung: Bell;
}

interface Ringer +dart {
    carillonOf(limit: int32): Carillon;
    towers(count: int32): map<int32, Bell>;
}
```

🎯 **Dart · Return Bells in a Variant and a Map**

```dart
@override
Carillon carillonOf(int limit) => CarillonRung((ring) => ring < limit);

@override
Map<int, Bell> towers(int count) => {for (var limit = 1; limit <= count; limit++) limit: (ring) => ring < limit};
```

🎯 **Dart · Ring the Bells a Variant and a Map Hold**

```dart
final carillonOf = journal.carillonOf(2);
final rings = carillonOf is CarillonRung && carillonOf.value(1);
final towers = journal.towers(2);
final towerRings = towers[2]?.call(1) == true;
```

#### 🔁 Callbacks in Async Operations

An async operation takes callbacks too. The operation keeps a plain callback until the implementation finishes it, so C++ may call it from a worker thread meanwhile. That thread waits while the isolate runs your function and then receives its answer, and an exception your function throws reaches C++ as a failure. An async operation also takes optional callbacks and completes with a callback that the caller owns. This code comes from [examples/dart/buffers](../../examples/dart/buffers).

📄 **IDL · Describe a Roll That Weighs Each Frame**

```idl
callback Weigh(frame: int32): int32;

interface Darkroom +cpp {
    async weighRoll(frames: int32, weigh: Weigh): int32;
    async scaleBy(factor: int32): Weigh;
}

interface Lab +dart {
    async weigh(frames: int32, weigh: Weigh): int32;
}
```

🎯 **Dart · Weigh a Roll From a C++ Worker Thread**

```dart
final total = await darkroom.weighRoll(4, (frame) => frame * 10);
final triple = await darkroom.scaleBy(3);
final fifteen = triple(5);
```

🎯 **Dart · Weigh Each Frame After an Await**

```dart
@override
Future<int> weigh(int frames, Weigh weigh) async {
  await Future<void>.delayed(Duration.zero);
  var total = 0;

  for (var frame = 1; frame <= frames; ++frame) {
    total += weigh(frame);
  }

  return total;
}
```

🟦 **C++ · Call the Dart Callback From a Worker Thread**

```cpp
void weighRoll(int32_t frames, Weigh weigh, polyglue::Completion<int32_t> completion) override {
    startWorker([frames, weigh = std::move(weigh), completion = std::move(completion)] {
        int32_t total = 0;

        try {
            for (int32_t frame = 1; frame <= frames; ++frame) {
                total += weigh(frame);
            }
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status());
            return;
        }

        (void)completion.complete(total);
    });
}
```

### 🌊 Streams

An operation that returns `Stream<T>` becomes a Dart `Stream<T>`. Here a C++ kennel streams the walks of its dogs.

📄 **IDL · Describe the Kennel**

```idl
record Walk {
    dog: string;
    minutes: int32;
}

interface Tag +cpp {
    name(): string;
}

interface Kennel +cpp {
    static create(): Kennel;
    walks(count: int32): Stream<Walk>;
    tags(count: int32): Stream<Tag>;
}
```

🎯 **Dart · Read the Walks**

```dart
final kennel = Kennel.create();

await for (final walk in kennel.walks(5)) {
  print('${walk.dog} walked ${walk.minutes} minutes');
}
```

- The stream can be listened to once. A second `listen` throws a `StateError`.
- Walks arrive in order, one for each turn of the event loop, so the isolate stays free for other work. Dart asks for the next walk only while the listener is not paused, so a slow listener never builds up a queue.
- Stopping early, with `take`, `break` or `cancel`, cancels the stream, and the next `send` of the C++ producer fails.
- A stream that the producer ends with a failure throws a `PolyGlueError` with that status, and its `details.message` is the message the producer gave.
- A stream nobody listens to is released when the collector frees it.
- When you call `PolyGlue.close()` while the stream is open, it ends with a `PolyGlueError` whose status is `closedContext`.
- A stream of interface references or `DataRef` items hands Dart a reference it owns, like the result of a call, so each object stays valid after the next item arrives.
- An async operation returns a `Future<Stream<T>>`. Await it, then listen to the stream.

🎯 **Dart · Keep the Tags**

```dart
final tags = await kennel.tags(2).toList();
print(tags.map((tag) => tag.name()).join(', '));
```

An item can also hold interfaces and `PolyGlueData` buffers inside a record, an optional, a list, a map, a `Result` or a variant, in both directions. Each item holds its own references.

📄 **IDL · Stream Frames in Both Directions**

```idl
record Frame {
    label: string;
    photo: DataRef;
}

interface Walker +dart {
    frames(): Stream<Frame>;
}

interface Kennel +cpp {
    frames(count: int32): Stream<Frame>;
}
```

🎯 **Dart · Stream New Frames to C++**

```dart
@override
Stream<Frame> frames() async* {
  yield Frame('frame 0', PolyGlueData.copyOf(Uint8List.fromList([1, 2])));
}
```

🎯 **Dart · Read the Frames C++ Streams**

```dart
final frames = await kennel.frames(2).toList();
```

This comes from [streams_check.dart](../../examples/dart/streams/streams_check.dart).

A Dart implementation returns any Dart `Stream<T>`, such as an `async*` function. PolyGlue listens to it on the isolate when the reader asks for the first item, and pauses it after each item until the reader asks for more. When the reader stops, PolyGlue cancels the subscription at once, even while your stream waits for something, so the `onCancel` of a `StreamController` runs. An `async*` function reaches its `finally` block at its next `yield`, as with every Dart listener. A stream nobody reads never starts. A stream that fails with a `PolyGlueError` ends with its status, and any other error ends it with `providerFailed`. Either way the reader receives the error's message.

📄 **IDL · Describe a Walker That Dart Implements**

```idl
interface Walker +dart {
    steps(count: int32): Stream<int64>;
}
```

🎯 **Dart · Send the Steps**

```dart
final class DartWalker implements Walker {
  @override
  Stream<BigInt> steps(int count) async* {
    for (var step = 1; step <= count; ++step) {
      yield BigInt.from(step);
    }
  }
}
```

An async operation of a Dart implementation returns a `Future<Stream<T>>`, and PolyGlue reads the stream once the future completes.

📄 **IDL · Describe a Pacer That Dart Implements**

```idl
interface Pacer +dart {
    async laps(count: int32): Stream<int64>;
}
```

🎯 **Dart · Send the Laps Later**

```dart
final class DartPacer implements Pacer {
  @override
  Future<Stream<BigInt>> laps(int count) async {
    await Future<void>.delayed(Duration.zero);
    return Stream<BigInt>.fromIterable([for (var lap = 1; lap <= count; ++lap) BigInt.from(lap)]);
  }
}
```

A Dart implementation runs on its isolate, so native code must not block the isolate while it reads the stream. In [examples/dart/streams](../../examples/dart/streams), a C++ trainer takes the stream during an async call and reads it on a worker thread, while Dart awaits the result.

### 🧬 Inheritance

A derived interface extends its base in Dart, so a derived object works wherever its base is expected. A reference Dart receives already has the most derived type its object offers, so `is` and `as` cast it down.

📄 **IDL · Describe Residents of a Refuge**

```idl
interface Resident +cpp {
    name(): string;
}

interface Animal : Resident +cpp {
    legs(): int32;
}

interface Dog : Animal +cpp {
    bark(times: int32): string;
}

interface Visitor +dart {
    nickname(): string;
}

interface Volunteer : Visitor +dart {
    hours(): int32;
}

interface Refuge +cpp {
    static create(): Refuge;
    admit(name: string, kind: int32): Resident;
    describe(animal: Animal): string;
    greet(visitor: Visitor): string;
}
```

🎯 **Dart · Cast a Resident Down to a Dog**

```dart
final resident = Refuge.create().admit('Rex', 2);

if (resident is Dog) {
  print('${resident.name()} says ${resident.bark(2)}');
}
```

🎯 **Dart · Implement a Volunteer**

```dart
final class Helper implements Volunteer {
  @override
  String nickname() => 'Bia';

  @override
  int hours() => 12;
}
```

🟦 **C++ · Cast a Visitor Down to a Volunteer**

```cpp
std::string greet(std::shared_ptr<Visitor> visitor) override {
    const auto volunteer = Volunteer::cast(visitor);
    return volunteer == nullptr ? "hello" : "thanks for " + std::to_string(volunteer->hours()) + " hours";
}
```

- A Dart object passed as a base keeps every view it implements, so `Volunteer::cast` in C++ finds a `Helper` passed as a `Visitor`.
- Dart can implement a derived interface only when it can also implement every interface it inherits.
- `release()` on any view frees the one native object behind it.

This comes from [inheritance_check.dart](../../examples/dart/inheritance/inheritance_check.dart).

#### 🧬 Inherit an Interface of Another Module

📄 **IDL · Describe a Critic That Inherits the Shelf Reader**

```idl
import shelf.{Book, Reader};

interface Critic : Reader +cpp +dart {
    stars(): int32;
}
```

🎯 **Dart · Implement a Critic**

```dart
final class DartCritic with Critic {
  @override
  int read(shelf.Book book) => book.pages - 3;

  @override
  int stars() => 3;
}
```

🎯 **Dart · Store a Dart Critic as the Shelf Reader**

```dart
shelf.ServiceRegistry.set<shelf.Reader>(DartCritic());
final critic = Critic.cast(shelf.ServiceRegistry.get<shelf.Reader>());
```

🟦 **C++ · Cast a Shelf Reader Down to a Critic**

```cpp
int32_t starsOf(std::shared_ptr<::app::shelf::Reader> reader) override {
    const auto critic = Critic::cast(reader);
    return critic ? critic->stars() : -1;
}
```

- A derived interface whose base comes from another module is a mixin class, so implement it with `with Critic` or `extends Critic`. Its generated `polyglueProvide` binds the object as `Critic`, so the object keeps every view when the shelf module passes or stores it.
- `Critic.cast` returns the same Dart object, a reference whose provider offers `Critic`, or `null`.
- A class Dart only calls is a base class with a public `polyglue()` constructor for generated proxies, so a call-only class of another module can extend it.
- Dart Web works the same way: a Dart object crosses as a JavaScript object with every operation of its most derived interface.

This comes from [linked_check.dart](../../examples/dart/linked/app/bin/linked_check.dart) on Dart Native and [journal_checks.dart](../../examples/dart/web/app/lib/journal_checks.dart) on Dart Native and Dart Web.

#### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous. Dart Native and Dart Web generate it.

📄 **IDL · Describe a Night Feeder That Is Also a Feeder**

```idl
interface Feeder +dart {
    async feed(grams: int32): int32;
}

interface NightFeeder : Feeder +dart {
    async lamp(): string;
    shift(): int32;
}
```

🎯 **Dart · Implement a Night Feeder**

```dart
final class DartNightFeeder implements NightFeeder {
  @override
  Future<int> feed(int grams) async => grams * 3;

  @override
  Future<String> lamp() async => 'lit';

  @override
  int shift() => 2;
}
```

🎯 **Dart · Store a Night Feeder as the Feeder**

```dart
ServiceRegistry.set<Feeder>(DartNightFeeder());
final grams = await ServiceRegistry.get<Feeder>().feed(4);
```

The slot binds the object as a night feeder, so the feeding it inherits reaches it and C++ casts it down.

🟦 **C++ · Read the Shift of the Stored Night Feeder**

```cpp
int32_t nightShift() override {
    const auto feeder = NightFeeder::cast(polyglue::ServiceRegistry::get<Feeder>());
    return feeder == nullptr ? -1 : feeder->shift();
}
```

A C++ `NightPump` returned as a `Pump` arrives as a `NightPump` and runs the pumping it inherits. [inheritance_check.dart](../../examples/dart/inheritance/inheritance_check.dart) also checks an `Aviary` that inherits the synchronous `Visitor`. [journal_checks.dart](../../examples/dart/web/app/lib/journal_checks.dart) checks a C++ `SignalBeacon` and a Dart `CampHearth` on Dart Native, Dart Web and Flutter Web.

### 🧱 Buffers

`DataView`, `MutableDataView` and `DataRef` parameters take a `PolyGlueData` from the package. It owns one reference to shared native bytes, so a call lends them without copying.

📄 **IDL · Describe a Darkroom That Edits Photos in Place**

```idl
interface Darkroom +cpp {
    static create(): Darkroom;
    checksum(photo: DataView): uint32;
    invert(photo: MutableDataView): void;
    keep(photo: DataRef): void;
    kept(): DataRef;
}
```

🎯 **Dart · Edit a Photo in Place**

```dart
final darkroom = Darkroom.create();
final photo = PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3]));
final sum = darkroom.checksum(photo);
darkroom.invert(photo);
final inverted = photo.toBytes();
```

- `PolyGlueData.copyOf` and `toBytes()` are the only copies. `PolyGlueData.copyCount()` returns the copies the runtime made and their total size.
- `PolyGlueData.allocate(size)` creates zero-filled storage, and `slice(offset, length)` refers to a range of the same storage.
- Storage that another reference shares cannot be written. A `MutableDataView` call on it throws a `PolyGlueError` with `PolyGlueStatus.invalidState`.
- `write(bytes, offset)` copies bytes into the storage. Bytes past the end throw `PolyGlueStatus.invalidArgument`.
- The collector frees a `PolyGlueData` when nothing refers to it. `release()` frees this reference at once, a second call does nothing and a later use throws `PolyGlueStatus.staleHandle`. The storage lives on while a slice or native code still holds it.

A Dart implementation receives buffers too. A `DataView` or `MutableDataView` is a `PolyGlueData` that lives only for the call: read or write it there, because any use after the call returns throws `PolyGlueStatus.staleHandle`. A `DataRef` it receives is its own reference, so it can keep it. A `DataRef` it returns goes to C++ without a copy. A `DataRef` inside a record, an optional, a list, a map value or a `Result` follows the same rules in both directions.

📄 **IDL · Describe a Retoucher Written in Dart**

```idl
interface Retoucher +dart {
    measure(photo: DataView): uint32;
    brighten(photo: MutableDataView): void;
    pin(photo: DataRef): void;
    print(size: int32): DataRef;
}
```

🎯 **Dart · Retouch the Photo C++ Lends**

```dart
final class DartRetoucher implements Retoucher {
  PolyGlueData? pinned;

  @override
  int measure(PolyGlueData photo) => photo.toBytes().fold(0, (sum, byte) => sum + byte);

  @override
  void brighten(PolyGlueData photo) {
    photo.write(Uint8List.fromList([for (final byte in photo.toBytes()) byte + 10]));
  }

  @override
  void pin(PolyGlueData photo) {
    pinned = photo;
  }

  @override
  PolyGlueData print(int size) {
    final printed = PolyGlueData.allocate(size);
    printed.write(Uint8List.fromList([for (var index = 0; index < size; ++index) 7 + index]));
    return printed;
  }
}
```

A Dart function passed as a callback receives buffers the same way.

🎯 **Dart · Tint a Photo in a Function**

```dart
final tinted = Darkroom.tint((photo, shade) {
  final offset = shade.toBytes()[0];
  photo.write(Uint8List.fromList(photo.toBytes().map((byte) => byte + offset).toList()));
  return PolyGlueData.copyOf(Uint8List.fromList([4, 2]));
});
```

This comes from [buffers_check.dart](../../examples/dart/buffers/buffers_check.dart).

An async operation takes and returns a `DataRef` too, in both directions. The operation keeps its own reference until it completes, so an `async` implementation can read it after an `await`.

📄 **IDL · Develop a Photo Asynchronously**

```idl
interface Lab +dart {
    async develop(photo: DataRef): DataRef;
}
```

🎯 **Dart · Develop the Photo C++ Passes**

```dart
final class DartLab implements Lab {
  @override
  Future<PolyGlueData> develop(PolyGlueData photo) async {
    await Future<void>.delayed(Duration.zero);
    return PolyGlueData.copyOf(Uint8List.fromList([for (final byte in photo.toBytes()) byte + 1]));
  }
}
```

🎯 **Dart · Develop a Photo in C++**

```dart
final film = await darkroom.develop(PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3])));
```

A `DataRef` also crosses inside the records, lists and optionals of an async operation, in both directions. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Proofs Asynchronously**

```idl
record Proof {
    photo: DataRef;
    caption: string;
}

interface Lab +dart {
    async mount(proofs: list<Proof>): optional<Proof>;
}

interface Darkroom +cpp {
    async album(proof: Proof): list<Proof>;
}
```

🎯 **Dart · Mount the Proofs C++ Passes**

```dart
@override
Future<Proof?> mount(List<Proof> proofs) async {
  await Future<void>.delayed(Duration.zero);
  return proofs.isEmpty ? null : Proof(proofs.last.photo, '${proofs.last.caption} mounted');
}
```

🎯 **Dart · Build an Album in C++**

```dart
final proofs = await darkroom.album(Proof(PolyGlueData.copyOf(Uint8List.fromList([4, 5, 6])), 'noon'));
```

### 🛑 Cancellation Tokens

A `CancellationToken` parameter takes a `CancellationToken` from the package. A `CancellationSource` owns the right to cancel: create a token with `token()` and cancel once with `cancel()`.

📄 **IDL · Describe a Clinic That Checks Its Token**

```idl
interface Clinic +cpp {
    static create(): Clinic;
    checkup(name: string, cancellation: CancellationToken): string;
    async treat(name: string, cancellation: CancellationToken): string;
}
```

🎯 **Dart · Cancel a Treatment With a Cancellation Source**

```dart
final source = CancellationSource();
final treatment = Clinic.create().treat('rex', source.token());
source.cancel();
```

- A call with a token that is already cancelled never enters the implementation and throws a `PolyGlueError` with `PolyGlueStatus.cancelled`. Cancelling while an async call waits ends it the same way.
- `isCancelled` tells whether the source cancelled. A token never cancels by itself.
- The collector frees a source and a token when nothing refers to them. `release()` frees one at once, a second call does nothing and a later use throws `PolyGlueStatus.staleHandle`. Releasing a source never cancels, and its tokens keep observing it.

A Dart implementation receives a token too. It holds its own reference to the token, so it can keep the token and read `isCancelled` after the call returns. On the Web the token follows the cancellation only until the call returns, as in JavaScript.

📄 **IDL · Describe a Nurse That Dart Implements**

```idl
interface Nurse +dart {
    triage(name: string, cancellation: CancellationToken): string;
    async watch(name: string, cancellation: CancellationToken): string;
}
```

🎯 **Dart · Read the Token C++ Passes**

```dart
final class DartNurse implements Nurse {
  @override
  String triage(String name, CancellationToken cancellation) => cancellation.isCancelled ? 'late $name' : 'triaged $name';

  @override
  Future<String> watch(String name, CancellationToken cancellation) async {
    await Future<void>.delayed(Duration.zero);
    return cancellation.isCancelled ? 'late $name' : 'watching $name';
  }
}
```

🟦 **C++ · Pass a Token to the Dart Nurse**

```cpp
polyglue::CancellationSource source;
auto answer = nurse->triage("rex", source.token());
source.cancel();
```

This comes from [cancellation_check.dart](../../examples/dart/cancellation/cancellation_check.dart).

### 🧾 Results

`Result<T, E>` becomes `Result<T, E>`, and `Result<void, E>` becomes `VoidResult<E>`. Check `isSuccess` before you read `value` or `error`. A result copies the lists and sets you give it, so later changes to them do not reach it. It keeps the map you pass, so do not change that map afterwards. This comes from the [login example](../../examples/login/login.idl).

📄 **IDL · Describe a Sign-In That Can Fail**

```idl
interface LoginService {
    async login(email: string, password: string): Result<Session, LoginError>;
}
```

🎯 **Dart · Sign In and Read the User**

```dart
final outcome = await login.login(email, password);
if (outcome.isSuccess) {
  print(outcome.value.userId);
} else {
  print(outcome.error);
}
```

A Dart provider returns `Result.success(value)` or `Result.failure(error)`. A runtime failure, such as a stopped provider, throws `PolyGlueError` instead of returning a failure.

A result can also be a parameter, a record field, a list element or an optional payload, in both directions.

📄 **IDL · Describe a Referee That Reviews Scores**

```idl
record Verdict {
    points: Result<int32, Denial>;
    note: Result<string, Failure>;
}

interface Referee +cpp {
    static create(): Referee;
    review(verdict: Verdict): Verdict;
    tally(scores: list<Result<int32, Denial>>, done: Result<void, Failure>): list<Result<int32, Denial>>;
}
```

🎯 **Dart · Review a Verdict and Tally Scores**

```dart
final referee = Referee.create();
final reviewed = referee.review(Verdict(Result<int, Denial>.success(41), Result<String, Failure>.failure(Failure(3, 'late'))));
print(reviewed.points.value);

final scores = referee.tally([Result<int, Denial>.success(1), Result<int, Denial>.failure(Denial.locked)], const VoidResult<Failure>.success());
print(scores.length);
```

This comes from [referee_check.dart](../../examples/dart/referee/referee_check.dart), which CI runs with a Dart scorer that C++ calls the same way.

### 🔁 Overloads

Dart has no overloads, so every overload of an operation needs its own `@dart.name`. Generation fails when one is missing or when two operations get the same Dart name. When a derived interface overloads an operation it inherits, the new operation needs its own `@dart.name`, and the inherited one keeps its name.

📄 **IDL · Describe a Pantry With Two Ways to Find**

```idl
interface Pantry +cpp {
    @dart.name("findById")
    find(id: int32): string;
    @dart.name("findByName")
    find(name: string): int32;
}
```

🎯 **Dart · Find an Item by Id and by Name**

```dart
final label = pantry.findById(42);
final length = pantry.findByName('four');
```

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes a `PolyGlueWeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or `null` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field and an optional value of a synchronous operation, in both directions, on native platforms and on the Web. A weak reference to a Dart implementation locks to the same Dart object, as `verifyOwnImplementations` in [buffers_check.dart](../../examples/dart/buffers/buffers_check.dart) checks. This code comes from [examples/dart/buffers](../../examples/dart/buffers), and [journal_checks.dart](../../examples/dart/web/app/lib/journal_checks.dart) runs the same checks natively and on the Web.

📄 **IDL · Remember a Darkroom Weakly**

```idl
record Sighting {
    name: string;
    target: WeakRef<Darkroom>;
    backup: optional<WeakRef<Darkroom>>;
}

interface Retoucher +dart {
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

🎯 **Dart · Hand C++ a Weak Darkroom**

```dart
final room = Darkroom.create();
final keeper = Darkroom.create();
final weak = Darkroom.weaken(room);
keeper.remember(weak);
final sighted = keeper.resight(Sighting('door', weak, backup: weak));
final locked = sighted.target.lock();
```

🎯 **Dart · Receive and Return Weak Darkrooms in an Implementation**

```dart
@override
PolyGlueWeakRef<Darkroom> notice(PolyGlueWeakRef<Darkroom> darkroom) {
  noticed = darkroom;
  return darkroom;
}

@override
Sighting redirect(PolyGlueWeakRef<Darkroom> darkroom, Sighting sighting) => Sighting('${sighting.name} redirected', darkroom, backup: sighting.target);
```

Each interface with instances gets a static `weaken()`, which weakens a reference that another language implements, such as the darkroom C++ created. Any other object fails with `PolyGlueStatus.invalidArgument`. The object `lock()` returns is a strong reference, so the implementation stays alive until you call its `release()` or the collector frees it. The weak reference has its own `release()`, which frees the weak ticket at once and never affects the implementation.

Lists, maps and results hold weak references too, on native platforms and on the Web, and each one stays weak.

📄 **IDL · Line Up Darkrooms Weakly**

```idl
interface Retoucher +dart {
    line(darkrooms: list<WeakRef<Darkroom>>): list<WeakRef<Darkroom>>;
    first(darkrooms: list<WeakRef<Darkroom>>): Result<WeakRef<Darkroom>, string>;
}

interface Darkroom +cpp {
    occupant(named: map<string, WeakRef<Darkroom>>, name: string): Result<WeakRef<Darkroom>, string>;
}
```

🎯 **Dart · Find the Darkroom of a Name**

```dart
final occupant = keeper.occupant({'attic': weak}, 'attic');

if (occupant.isSuccess) {
  final darkroom = occupant.value.lock();
}
```

🎯 **Dart · Receive and Return Lists and Results of Weak References**

```dart
@override
List<PolyGlueWeakRef<Darkroom>> line(List<PolyGlueWeakRef<Darkroom>> darkrooms) => darkrooms.reversed.toList();

@override
Result<PolyGlueWeakRef<Darkroom>, String> first(List<PolyGlueWeakRef<Darkroom>> darkrooms) => darkrooms.isEmpty ? Result.failure('nobody') : Result.success(darkrooms.first);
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

🎯 **Dart · Regroup a Crowd**

```dart
final backup = Darkroom.weaken(keeper);
final crowd = Crowd([weak, backup], {'attic': weak}, Result.success(backup));
final regrouped = keeper.regroup(crowd);
final first = regrouped.members.first.lock();
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Darkrooms**

```idl
interface Darkroom +cpp {
    async noticeLater(room: WeakRef<Darkroom>): WeakRef<Darkroom>;
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}

interface Retoucher +dart {
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}
```

🎯 **Dart · Regroup a Crowd Later**

```dart
@override
Future<Crowd> regroupLater(PolyGlueWeakRef<Darkroom> lead, Crowd crowd) async {
  await Future<void>.delayed(Duration.zero);
  return Crowd(crowd.members.reversed.toList(), crowd.rooms, Result.success(lead));
}
```

🎯 **Dart · Await Weak Darkrooms**

```dart
final noticed = await keeper.noticeLater(weak);
final regrouped = await keeper.regroupLater(weak, crowd);
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Darkrooms**

```idl
interface Darkroom +cpp {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}

interface Retoucher +dart {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}
```

🎯 **Dart · Stream the Members**

```dart
@override
Stream<PolyGlueWeakRef<Darkroom>> members(Crowd crowd) => Stream<PolyGlueWeakRef<Darkroom>>.fromIterable(crowd.members);
```

🎯 **Dart · Read Weak Darkrooms**

```dart
final members = await keeper.members(crowd).toList();
```

### ✏️ Names

`@c.name` changes the name used in the shared C symbols of every target. The Dart names stay the IDL names.

📄 **IDL · Describe a Store With a Custom C Name**

```idl
@c.name("key_store")
interface Store {
    reset(): void;
}
```

🎯 **Dart · Set and Reset the Store**

```dart
ServiceRegistry.set<Store>(LocalStore());
ServiceRegistry.get<Store>().reset();
```

In a module named `shop`, the C bind function becomes `shop_key_store_bind`. `@cpp.name` changes only the C++ names.

A name that Dart reserves stops generation with `DART_NAME_COLLISION`, because PolyGlue never renames a public name by itself. That happens with words such as `in`, `is`, `with`, `final` and `var`, with the members every object has, such as `hashCode`, and with the two types every package exports, `PolyGlue` and `ServiceRegistry`. `@dart.name` gives the declaration, operation or parameter another name in Dart only. Dart accepts words such as `get`, `set` and `external` as operation names, so they need no annotation.

📄 **IDL · Rename a Parameter Dart Reserves**

```idl
interface Journal +cpp {
    find(@dart.name("section") in: string): string;
}
```

🎯 **Dart · Call the Operation**

```dart
final entry = journal.find('travel');
```

#### 🎪 Types Named Like Dart Types

A type of yours can have the name of a Dart type, such as `Set`, `List` or `Future`, or of a type of the support package, such as `PolyGlueError`. The generated code keeps the two apart, and your app does the same with an import prefix.

📄 **IDL · Declare a Set of a Festival**

```idl
record Set {
    band: string;
    songs: list<string>;
    minutes: map<string, int32>;
    tags: set<string>;
    poster: bytes;
}
```

🎯 **Dart · Use the Festival's Set Next to Dart's Own**

```dart
import 'dart:typed_data';

import 'package:festival/festival.dart' as festival;

final opening = festival.Set('Tide', ['Wave', 'Foam'], {'Wave': 4, 'Foam': 5}, {'rock'}, Uint8List.fromList([7]));
```

When your module declares a type of the support package, the generated package exports yours. To catch PolyGlue's own error, import it from the support package.

🎯 **Dart · Catch the Error of PolyGlue**

```dart
import 'package:polyglue_support/polyglue_error.dart';

try {
  plans.cancel();
} on PolyGlueError catch (error) {
  print(error.details!.message);
}
```

This comes from [festival_check.dart](../../examples/dart/names/festival_check.dart), which CI runs.

## 🚀 Next Steps

- [IDL feature guide](../idl-feature-guide.md) explains every IDL construct.
- [Cross-layer calls](../cross-layer-calls.md) shows how layers in different languages share services.
- [Configuration](../configuration.md) lists every `module.yaml` setting.
- [Getting started](../getting-started.md) walks through a first project.
