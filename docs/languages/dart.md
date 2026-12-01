# PolyGlue for Dart

PolyGlue lets Dart code and native code call each other inside one process. You describe your types and interfaces once in IDL. PolyGlue writes a Dart package that uses `dart:ffi`, plus a small C++ adapter that you compile into your native library. Dart can then call a C++ provider, and C++ can call a provider written in Dart. This page covers Dart Native, which means the Dart VM, AOT executables and Flutter apps.

## Generate and build

This page uses the `messages` example, which CI builds and runs on Linux, macOS and Windows. Its IDL is in [examples/native-values/messages.idl](../../examples/native-values/messages.idl) and its module manifest is [examples/native-values/module.yaml](../../examples/native-values/module.yaml).

### 1. Generate the code

Generate the Dart bundle. If your provider is written in C++, also generate the C++ bundle.

```bash
uv run --locked polyglue generate --config examples/native-values/module.yaml --target dart --output build/messages/bundle
uv run --locked polyglue generate --config examples/native-values/module.yaml --target cpp --output build/messages/cpp
```

The Dart bundle contains:

| Path | What it is |
| --- | --- |
| `dart/` | The Dart package. Import `package:polyglue_generated_messages/polyglue.dart`. |
| `polyglue-dart.cpp` | The FFI adapter. Compile it into your native library. |
| `polyglue-native.h` | The shared C interface of the module. |
| `support/` | The PolyGlue runtime as a CMake project. |
| `polyglue-manifest.json`, `polyglue-abi.json` | Records of what was generated. You do not edit them. |

The package name defaults to `polyglue_generated_<module>`. To choose another name, set it in `module.yaml`. See [configuration](../configuration.md).

```yaml
targets:
  dart:
    package: messages_bindings
```

### 2. Build the native library

Add the runtime and the Dart support to your CMake project. Then build one shared library that holds your provider code and `polyglue-dart.cpp`. This is the pattern from [examples/dart/CMakeLists.txt](../../examples/dart/CMakeLists.txt).

```cmake
add_subdirectory("${POLYGLUE_DART_BUNDLE}/support" support)
include("${POLYGLUE_DART_BUNDLE}/support/dart/dart-target.cmake")

add_library(messages-dart SHARED store-provider.cpp "${POLYGLUE_DART_BUNDLE}/polyglue-dart.cpp")
target_include_directories(messages-dart PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_DART_BUNDLE}")
target_link_libraries(messages-dart PRIVATE PolyGlue::dart)
```

Pass the two bundle folders when you configure. You need CMake and a C++20 compiler.

```bash
cmake -S my-native -B build/messages/native -DPOLYGLUE_DART_BUNDLE="$PWD/build/messages/bundle" -DPOLYGLUE_CPP_BUNDLE="$PWD/build/messages/cpp" -DCMAKE_BUILD_TYPE=Release
cmake --build build/messages/native --config Release --parallel
```

The result is `libmessages-dart.dylib` on macOS, `libmessages-dart.so` on Linux and `messages-dart.dll` on Windows.

### 3. Add the package and load the library

Add the generated package to your app as a path dependency.

```yaml
dependencies:
  polyglue_generated_messages:
    path: ../bundle/dart
```

Open the library, attach the bindings and open a context. `NativeBindings.attach` checks that the library was built from the same bundle. A library from another bundle fails with a `PolyGlueError`.

```dart
import 'dart:ffi';

import 'package:polyglue_generated_messages/polyglue.dart';

final library = DynamicLibrary.open(path);
final bindings = NativeBindings.attach(library);
final context = bindings.openContext();
```

Close everything in reverse order when you are done. Close each `ProviderOwner` first. If Dart provided an interface, `await bindings.drainCallbacks()`. Then call `context.close()` and `bindings.close()`.

The full commands that CI runs, including `dart pub get` and an AOT build with `dart compile exe`, are in the Values step of [.github/workflows/dart.yml](../../.github/workflows/dart.yml).

## Implement and call an interface

The `messages` example has one interface. Here is the IDL.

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

### Dart calls a C++ provider

Implement the interface in C++ with the generated C++ class. Then export one C function that binds your provider into a context. Dart calls that function to get a provider. This pattern comes from [values-interop.cpp](../../examples/native-values/values-interop.cpp) and [login-provider.cpp](../../examples/login/login-provider.cpp).

```cpp
#include <polyglue/dart-attachment.hpp>

#include "polyglue-native.hpp"

class StoreProvider final : public messages::Store {
   public:
    messages::Packet echo(messages::Packet input) override { return input; }
    std::string text(std::string input) override { return input; }
    std::vector<std::uint8_t> binary(std::vector<std::uint8_t> input) override { return input; }
    std::uint64_t length(std::string input) override { return input.size(); }
};

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind(const polyglue_token* context, polyglue_token* owner) {
    try {
        std::unique_ptr<messages::Store> provider = std::make_unique<StoreProvider>();
        return messages::Store::bind(*context, provider, owner);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}
```

In Dart, look up that function and pass it to `bindNative`. You get a `ProviderOwner`. Call the provider inside `connectStore`. This comes from [values_check.dart](../../examples/dart/values/values_check.dart).

```dart
typedef _BindNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _Bind = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);

final bind = library.lookupFunction<_BindNative, _Bind>('polyglue_fixture_bind');
final cpp = bindings.bindNative(context, bind);
try {
  bindings.connectStore(cpp, (store) {
    print(store.text('Olá'));
    print(store.length('Olá'));
  });
} finally {
  cpp.close();
}
```

The `store` object is valid only inside the `connectStore` callback. For an interface without async operations, the callback must be synchronous.

### C++ calls a Dart provider

Implement the generated Dart interface. This comes from [checking_store.dart](../../examples/dart/values/checking_store.dart).

```dart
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

Bind it with `bindStore`. Then hand the owner to a native function with `withNativeOwner`.

```dart
typedef _OwnerNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _OwnerCall = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);

final verify = library.lookupFunction<_OwnerNative, _OwnerCall>('polyglue_fixture_verify');
final dartOwner = bindings.bindStore(context, CheckingStore());
try {
  final status = dartOwner.withNativeOwner(verify);
} finally {
  dartOwner.close();
  await bindings.drainCallbacks();
}
```

The native function opens a `polyglue::dart::Entry` and then uses the Dart provider through the normal C++ API. This comes from [values-fixture.cpp](../../examples/dart/values/values-fixture.cpp) and [values-interop.cpp](../../examples/native-values/values-interop.cpp).

```cpp
#include <polyglue/dart-entry.hpp>

#include "polyglue-native.hpp"

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(polyglue::dart::Attachment* attachment, const polyglue_token* owner) {
    const polyglue::dart::Entry entry(attachment);
    try {
        const auto store = messages::Store::connect(*owner);
        return store->text("hello") == "hello" ? POLYGLUE_OK : POLYGLUE_INTERNAL_ERROR;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}
```

If the Dart provider throws, C++ receives a `polyglue::RuntimeError`. A thrown `PolyGlueError` keeps its status. Any other exception becomes `PolyGlueStatus.providerFailed`.

### Isolates

PolyGlue respects Dart isolates. These rules come from [interop_check.dart](../../examples/dart/interop_check.dart).

- Each isolate opens the library and calls `NativeBindings.attach` itself. Contexts and owners belong to the attachment that created them. Using them from another attachment fails with `PolyGlueStatus.invalidOrigin`.
- A Dart provider runs only on its own isolate thread, during an FFI call that the isolate started. The native code marks that call with `polyglue::dart::Entry`. A call from any other native thread fails with `PolyGlueStatus.invalidState` and never enters Dart.
- Synchronous calls into Dart run inline. PolyGlue never uses `NativeCallable.listener` for them.
- Async results come back on the isolate that made the call.
- A worker isolate can use PolyGlue too. Attach, open a context and close everything inside that isolate, for example inside `Isolate.run`.

## Set and use services

Every interface has one service slot for the whole app. `bindings.services` reaches the slots from this isolate. Set your implementation so other layers can use it, and get services that other layers set.

```dart
final services = bindings.services;
services.set<Store>(CheckingStore());

final store = services.get<Store>();
final reply = store.text('hello');
```

`get` returns an object that reaches the implementation in the slot at the time of each call, in whatever language it lives. A call made while the slot is empty throws `PolyGlueError` with the status `PolyGlueStatus.missingService`. The last set wins, `clear<T>()` empties the slot and never brings back an earlier implementation, and `contains<T>()` tells you whether the slot holds an implementation right now.

After the data of your implementation changes, call `notify<T>()`. `observe<T>()` returns a `Stream<void>`. It emits once when you start listening and again after every set, clear and notify.

```dart
final subscription = services.observe<Store>().listen((_) {
  print(services.contains<Store>());
});
```

Other languages call a Dart implementation only while Dart is calling into native code through PolyGlue, because Dart runs it on its isolate. A call from another thread fails without entering Dart. Before the isolate ends, cancel your subscriptions and call `await services.close()`. It clears the slots Dart set, closes Dart's observations and releases Dart's service references. The full example is [interop_check.dart](../../examples/dart/interop_check.dart). [Share services between layers](../cross-layer-calls.md#dart) implements and uses a media player.

## Flutter

Two Flutter apps run in CI on macOS, on an iOS simulator and on an Android emulator. Each one generates the bindings, builds the native library with CMake and bundles it with a Flutter build hook in `hook/build.dart`.

- [examples/flutter/login](../../examples/flutter/login/README.md) shows a sign-in form. It calls the generated `LoginService`, and a C++ provider sends the request to an HTTP API.
- [examples/flutter/audio](../../examples/flutter/audio/README.md) shows a player. Dart calls the generated `AudioPlayer`. Kotlin provides it with `MediaPlayer` on Android, and Swift provides it with `AVAudioPlayer` on Apple platforms.

The app loads the bundled library by its platform name, as in [main.dart](../../examples/flutter/login/lib/main.dart).

```dart
final library = DynamicLibrary.open(Platform.isAndroid ? 'liblogin-dart.so' : '@rpath/login-dart.framework/login-dart');
```

Run an example from the repository root with `sh examples/flutter/login/check.sh`. Each README lists the Flutter version and the iOS and Android options.

## Types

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
| `Result<T, E>` | `Result<T, E>` |
| `Result<void, E>` | `VoidResult<E>` |
| `async` operation returning `T` | `Future<T>` |
| `void` | `void` |

A value outside the range of its IDL type throws a `RangeError`. A finite `double` too large for `float32` also throws a `RangeError`. Other values are rounded to the nearest `float32`.

## Features

### Records and field defaults

A record becomes an immutable Dart class. Fields without a default are positional arguments, and fields with a default or an `optional` type are named arguments.

```idl
record Profile {
    name: string;
    retries: int32 = 3;
    limit: uint64 = 100;
    nickname: optional<string>;
}
```

```dart
final basic = Profile('Ana');
final custom = Profile('Ana', retries: 5, limit: FieldValue(BigInt.from(500)), nickname: 'ana');
```

Dart needs constant parameter defaults, so a field whose default is a `BigInt`, an array or a list takes a `FieldValue`. The record field itself still has the plain type, here `BigInt`.

### Text and bytes

`string` becomes `String` and `bytes` becomes `Uint8List`.

```idl
interface Store {
    echo(text: string): string;
    copy(data: bytes): bytes;
}
```

```dart
final text = store.echo('Olá 💡');
final data = store.copy(Uint8List.fromList([0, 255]));
```

Bytes are copied in both directions, so changing your list later does not change the call. A `String` with an unpaired surrogate fails with `PolyGlueError` status `PolyGlueStatus.invalidArgument`.

### Enums

An IDL enum becomes a Dart `enum` that keeps the declared values.

```idl
enum Mode {
    Idle = 0,
    Busy = 1,
}
```

```dart
final mode = Mode.Busy;
final raw = mode.rawValue;
final parsed = Mode.fromRawValue(0);
```

`fromRawValue` throws `PolyGlueError` status `PolyGlueStatus.invalidArgument` for an unknown value.

### Flags

A flags type becomes an immutable class that you combine with bit operators.

```idl
flags Access {
    Read = 1,
    Write = 2,
}
```

```dart
final access = Access.Read | Access.Write;
final canWrite = (access & Access.Write) == Access.Write;
final empty = Access.fromBits(0);
```

`fromBits` throws `PolyGlueError` status `PolyGlueStatus.invalidArgument` for bits that the IDL does not declare.

### Optionals

`optional<T>` becomes a nullable Dart type.

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

```dart
final missing = store.find(null);
final found = store.find('key');
```

`null` and an empty value stay different. An empty string is not `null`.

### Arrays

An `array` of numbers becomes a typed-data list. Arrays of `bool` and 64-bit integers use `List<bool>` and `List<BigInt>`.

```idl
interface Store {
    sum(values: array<int32>): array<int32>;
}
```

```dart
final result = store.sum(Int32List.fromList([1, 2, 3]));
```

Calls copy arrays across FFI. Arrays inside records are independent snapshots that you cannot modify.

### Lists

A `list` becomes a Dart `List`. Lists of scalars, `string` and `bytes` are available.

```idl
interface Store {
    echo(values: list<string>): list<string>;
}
```

```dart
final names = store.echo(['first', '', 'first']);
```

Lists keep order, duplicates and empty elements. Returned lists are read-only snapshots.

### Interfaces

An interface becomes an `abstract interface class`. Use `bindNative` to get a native provider, `bind<Name>` to provide it from Dart and `connect<Name>` to call it.

```idl
interface Store {
    reset(): void;
}
```

```dart
final class LocalStore implements Store {
  @override
  void reset() {}
}

final owner = bindings.bindStore(context, LocalStore());
bindings.connectStore(owner, (store) => store.reset());
owner.close();
```

Close every owner yourself. Await `drainCallbacks()` before you close the context of a Dart provider.

### Async operations

An `async` operation returns a `Future`. The `connect<Name>` call also returns a `Future` and accepts an async callback.

```idl
interface Store {
    async load(id: int32): string;
}
```

```dart
final text = await bindings.connectStore(owner, (store) => store.load(7));
```

Dart can await async operations of a native provider. An interface with async operations has no `bind<Name>` method, so Dart cannot provide it yet.

### Results

`Result<T, E>` becomes `Result<T, E>`, and `Result<void, E>` becomes `VoidResult<E>`. Check `isSuccess` before you read `value` or `error`. This comes from the [login example](../../examples/login/login.idl).

```idl
interface LoginService {
    async login(email: string, password: string): Result<Session, LoginError>;
}
```

```dart
final outcome = await login.login(email, password);
if (outcome.isSuccess) {
  print(outcome.value.userId);
} else {
  print(outcome.error);
}
```

A Dart provider returns `Result.success(value)` or `Result.failure(error)`. A runtime failure, such as a stopped provider, throws `PolyGlueError` instead of returning a failure.

### Names

`@c.name` changes the name used in the shared C symbols of every target. The Dart names stay the IDL names.

```idl
@c.name("key_store")
interface Store {
    reset(): void;
}
```

```dart
final owner = bindings.bindStore(context, LocalStore());
bindings.connectStore(owner, (store) => store.reset());
```

In a module named `shop`, the C bind function becomes `polyglue_shop_interface_key_store_bind`. `@cpp.name` changes only the C++ names.

## Not available yet

These features are not generated for Dart yet. Using them with the `dart` target fails at generation time.

- Lists of records, enums or flags.
- Sets and maps.
- Variants.
- `date`, `timestamp` and `duration`.
- Public constants.
- Interface references as values, such as parameters, results or record fields.
- Interface inheritance.
- Overloads.
- Generic records and specializations.
- Callbacks.
- Streams.
- `DataView`, `MutableDataView` and `DataRef`.
- `CancellationToken`.
- `uuid`.
- Static operations.
- `WeakRef`.
- Private records, enums, flags and interfaces. A private constant still works as a field default.
- Async providers written in Dart.
- `@dart.name`.
- Dart Web. Only Dart Native is generated.

## Next steps

- [IDL feature guide](../idl-feature-guide.md) explains every IDL construct.
- [Cross-layer calls](../cross-layer-calls.md) shows how layers in different languages share services.
- [Configuration](../configuration.md) lists every `module.yaml` setting.
- [Getting started](../getting-started.md) walks through a first project.
