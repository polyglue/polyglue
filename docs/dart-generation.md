# Generate Dart Native bindings

The Dart target emits a source package and a C++ FFI adapter for boolean, integer, floating-point, enum, flags, text, bytes, primitive list, scalar array and record contracts. It uses the same [native runtime](native-support.md) as C and C++. Dart models use `BigInt` for both signed and unsigned 64-bit integers and retain exact values in nested records. Floating-point fields use `double`. Conversion to float32 rounds to nearest with ties to even and rejects finite overflow.

The example uses Dart 3.14.1 and CMake. The command below uses the macOS library name. On Linux use `libarithmetic-dart.so`. With the Visual Studio generator use `Release/arithmetic-dart.dll` inside the native build directory.

```bash
uv sync --locked
work="$PWD/build/dart"
mkdir -p "$work/app/bin"
uv run --locked polyglue generate --target dart --config examples/wasm/module.yaml --output "$work/bundle"
cmake -S examples/dart -B "$work/native" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --config Release --parallel
dart analyze --fatal-infos "$work/bundle/dart/lib"
cp examples/dart/pubspec.yaml examples/dart/pubspec.lock "$work/app/"
cp examples/dart/*.dart "$work/app/bin/"
cd "$work/app"
dart pub get --offline --enforce-lockfile
dart run bin/interop_check.dart ../native/libarithmetic-dart.dylib
dart compile exe bin/interop_check.dart -o interop-check
./interop-check ../native/libarithmetic-dart.dylib
```

Add the generated `dart/` package as a path dependency in the consuming Dart project. Use the bundled native support project and include `support/dart/dart-target.cmake` in the consumer's CMake build. Compile `polyglue-dart.cpp` into the application-owned shared library and link `PolyGlue::dart`.

Use `Mode.Current` for an enum case and `Mode.fromRawValue(7)` to resolve its assigned value. Flags are immutable values that combine with `|`, `&`, `^` and `~`. For example, `Access.Read | Access.Remote` preserves bit 31. `Access.fromBits(0)` creates the empty mask. Unknown values and bits fail validation. The FFI adapter rejects oversized words before converting them to the 32-bit values in the C contract. [Shared IDL](../examples/nominal/modes.idl) · [Dart fixture](../examples/dart/nominal/nominal_check.dart) · [Build commands](../.github/workflows/dart.yml)

Each isolate explicitly opens its library, calls `NativeBindings.attach` to check the generated contract and opens its own context. `bindProbe` registers a Dart provider in that attachment. `connectProbe(owner, use)` retains a separate ticket for the synchronous scope and releases it before returning. Close provider owners explicitly.

A synchronous Dart provider runs only inside an admitted FFI call on the isolate's originating thread. Foreign native threads receive a status before reaching Dart. The separately rooted release listener delivers native release notifications to the owning isolate. After stopping native work and releasing the last tickets, await `drainCallbacks()`, close the contexts and then close the attachment. Attachment close reports pending resources if native release or delivery is still outstanding.

This profile covers Dart Native. Dart Web, Flutter plugins, Dart async providers, streams and forced isolate teardown remain open.

The [cross-layer calls guide](cross-layer-calls.md) uses a login service and an audio player to show how a native app connects typed Dart interfaces to their providers.

## Text and bytes

Use `String` for `string` and `Uint8List` for `bytes`. Text preserves the exact Unicode scalar sequence, including leading U+FEFF, decomposed characters and embedded NUL. An unpaired surrogate in an argument reports `POLYGLUE_INVALID_ARGUMENT`. A malformed text result reports `POLYGLUE_INVALID_DESCRIPTOR`.

Records copy byte arrays on construction and on field access. Binary call results own independent data. Keep the generated Dart package and its native library from the same bundle so the attachment can verify the FFI contract before calling providers. [Shared IDL](../examples/native-values/messages.idl) · [Dart and C++ example](../examples/dart/values/values_check.dart) · [Build commands](../.github/workflows/dart.yml)

## Async calls to native providers

Dart consumers can call generated C and C++ providers asynchronously with scalars, enums, flags, text, bytes, records and void. An interface with async methods uses a connection scope that can await its calls. The scope retains the provider until its callback completes.

```dart
final greeting = await bindings.connectMessages(owner, (messages) async {
  return await messages.text('Olá');
});
```

The call captures its arguments before returning a `Future`. A provider can complete inline or on an application-owned worker. The bridge wakes the originating Dart isolate and decodes the result before committing delivery. Wait for accepted calls before closing the connection and attachment. To stop the context with work pending, begin context close, handle cancellation on the awaiting futures and finish provider cleanup before retrying the close.

The provider owns where its work runs. Schedule blocking work on an application-owned executor so it does not hold the Dart isolate during the initial FFI call. [Async Dart fixture](../examples/dart/async/async_check.dart) · [C++ provider](../examples/dart/async/async-fixture.cpp) · [Build commands](../.github/workflows/dart.yml)

## Business results

An IDL return of `Result<T, E>` maps to Dart `Result<T, E>`. Use `isSuccess` before reading `value` or `error`. A return of `Result<void, E>` maps to `VoidResult<E>`, whose success has no payload.

```dart
final outcome = await login.login(email, password);
if (outcome.isSuccess) {
  showSession(outcome.value);
} else {
  showLoginError(outcome.error);
}
```

Dart can return a business result from a synchronous provider using the `success` and `failure` constructors. Binary payloads are copied into independent read-only values. Runtime failures such as a stale provider or a failed invocation raise `PolyGlueError`. [Login IDL](../examples/native-result/login.idl) · [Dart and C++ fixture](../examples/dart/result/result_check.dart)

## Optional values

IDL `optional<T>` becomes `T?`. Pass `null` explicitly to an operation. Optional record fields and fields with a declared default are named constructor arguments. Omitting an optional field without a default gives it `null`.

```dart
final missing = await preferences.lookup(null);
final empty = await preferences.lookup('');
final input = Search(filter: Selection(enabled: false, limit: 0));
final selected = preferences.select(input);
```

A present empty string or byte array keeps its value. A successful absent result, a business failure with an absent payload and a runtime failure each keep their own state. The fixture runs with Dart JIT and AOT and uses both a C++ provider and a synchronous Dart provider. [Preferences IDL](../examples/native-optional/preferences.idl) · [Dart fixture](../examples/dart/optional/optional_check.dart)

## Record defaults

Omit a field to use its declared default. For an optional field like `biography`, passing `null` overrides the default with absence. Dart requires parameter defaults to be compile-time constants. For a non-null `BigInt` default, use `FieldValue` to supply an explicit constructor argument. The constructed properties are still `BigInt` or `BigInt?`. [Dart named parameters](https://dart.dev/language/functions#named-parameters) · [BigInt API](https://api.dart.dev/dart-core/BigInt-class.html)

```dart
final defaults = ProfileSettings(BigInt.from(7));
final cleared = ProfileSettings(BigInt.from(7), biography: null, maximum: FieldValue(BigInt.zero), revision: const FieldValue(null));
```

The fixture checks signed and unsigned 64-bit limits and passes explicit absence through the FFI bridge. [Settings IDL](../examples/native-optional/record-defaults.idl) · [Dart fixture](../examples/dart/optional/optional_check.dart)

## Scalar arrays

Use the matching typed-data list for integers up to 32 bits and for floating-point values. For example, `array<float32>` uses `Float32List`. Boolean arrays use `List<bool>`. Both signed and unsigned 64-bit arrays use `List<BigInt>` with range checks.

```dart
final exact = store.wide([BigInt.parse('18446744073709551615')]);
final packet = Packet('x', samples: Float32List.fromList([-0.0, 1.5]));
final cleared = ArrayDefaults(unsignedValues: const FieldValue<List<BigInt>?>(null));
```

Calls copy the arrays across FFI. Records hold independent, unmodifiable snapshots. Omitted fields use their declared defaults. Use `FieldValue` to override a non-null array default. An empty list and `null` remain distinct. Dart can supply synchronous implementations and await native async calls that carry arrays. [Shared IDL](../examples/native-arrays/arrays.idl) · [Dart fixture](../examples/dart/arrays/array_check.dart)

## Primitive lists

IDL `list<T>` uses Dart `List<T>`. Use `List<bool>` for booleans, `List<int>` for integers up to 32 bits, `List<BigInt>` for 64-bit integers and `List<double>` for floating-point numbers. Text and byte lists use `List<String>` and `List<Uint8List>`.

```dart
final input = ListPacket(names: FieldValue(['first', '', 'first']), blobs: [Uint8List.fromList([0, 255])]);
final numbers = store.numbers([255, 0, 255]);
final outcome = await store.transfer('x', input);
```

Lists preserve order, duplicates and empty elements. Returned lists and record fields own read-only snapshots, including each mutable byte element. Declared defaults apply when a field is omitted. Optional fields distinguish `null` from an empty list. Use `FieldValue` to override a declared list default. Lists work in synchronous calls with Dart and native providers, and in asynchronous calls to native providers. [IDL](../examples/native-arrays/dart-sync.idl) · [Dart fixture](../examples/dart/arrays/array_check.dart)
