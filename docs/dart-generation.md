# Generate Dart Native bindings

The Dart target emits a source package and a C++ FFI adapter for synchronous boolean, integer, floating-point, enum, flags, text, bytes and record contracts. It uses the same [native runtime](native-support.md) as C and C++. Dart models use `BigInt` for both signed and unsigned 64-bit integers and retain exact values in nested records. Floating-point fields use `double`. Conversion to float32 rounds to nearest with ties to even and rejects finite overflow.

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

This profile covers Dart Native. Dart Web, Flutter plugins, async IDL operations, streams, and forced isolate teardown remain open.

The [cross-layer calls guide](cross-layer-calls.md) uses a login service and an audio player to show how a native app connects typed Dart interfaces to their providers.

## Text and bytes

Use `String` for `string` and `Uint8List` for `bytes`. Text preserves the exact Unicode scalar sequence, including leading U+FEFF, decomposed characters and embedded NUL. An unpaired surrogate in an argument reports `PG_INVALID_ARGUMENT`. A malformed text result reports `PG_INVALID_DESCRIPTOR`.

Records copy byte arrays on construction and on field access. Binary call results own independent data. Keep the generated Dart package and its native library from the same bundle so the attachment can verify the FFI contract before calling providers. [Shared IDL](../examples/native-values/messages.idl) · [Dart and C++ example](../examples/dart/values/values_check.dart) · [Build commands](../.github/workflows/dart.yml)
