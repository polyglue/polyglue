# Generate Swift bindings

The Swift backend accepts synchronous contracts over booleans, fixed-width integers, floating-point scalars, closed enums, flags, text, bytes and records. Swift owns the public value structs and throwing instance protocols. The generated Clang module connects them to the same C ABI used by [C and C++](native-generation.md).

```bash
uv sync --locked
mkdir -p build/apple/modules
work="$PWD/build/apple"
uv run --locked polyglue generate --target swift --config examples/native/module.yaml --output "$work/swift"
uv run --locked polyglue generate --target cpp --config examples/native/module.yaml --output "$work/cpp"
cmake -S examples/apple -B "$work/native" -DPOLYGLUE_SWIFT_BUNDLE="$work/swift" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel
swiftc -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$work/swift/native-abi" -Xcc "-I$work/swift/support/c/include" -parse-as-library -module-name CalculatorBindings -emit-module -emit-module-path "$work/modules/CalculatorBindings.swiftmodule" -emit-library -static "$work/swift/polyglue-native.swift" "$work/swift/support/swift/"*.swift -o "$work/modules/libCalculatorBindings.a"
swiftc -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$work/swift/native-abi" -I "$work/modules" -I examples/apple -Xcc "-I$work/swift/support/c/include" examples/apple/*.swift "$work/modules/libCalculatorBindings.a" "$work/native/libapple-fixture.a" "$work/native/support/libpolyglue-runtime.a" -lc++ -o "$work/calculator"
"$work/calculator"
```

The example imports `CalculatorBindings` as a separate Swift module. It calls a C++ provider from Swift and a Swift provider from an application-owned C++ thread. For an iOS simulator build, give CMake the iOS simulator SDK, architecture and deployment version. Pass the same SDK and simulator target triple to both Swift compilation steps through `xcrun --sdk iphonesimulator swiftc`. Run the linked fixture on the selected booted simulator using `xcrun simctl spawn`.

The enum and flags example imports `ModeBindings`. An enum's `rawValue` is its assigned `Int32` value. A flags value uses Swift's `OptionSet` and carries a `UInt32` mask. The call rejects unknown bits before entering the provider and rejects invalid values returned by a provider. [IDL](../examples/nominal/modes.idl) · [Interop fixture](../examples/apple/nominal/NominalCheck.swift) · [Build commands](../.github/workflows/swift.yml)

Provider registration takes an explicit native context and requires a `Sendable` Swift implementation. Use an implementation whose methods and final destruction can run on the calling native thread. `bind` holds the Swift implementation and typed table until the native runtime destroys the last reference. `connect` retains a separate ticket. `close()` releases a Swift owner. An explicitly retained native ticket must be released by its native consumer.

The initial profile exercises direct calls in one native image. A combined Objective-C and native Swift product and physical-device verification remain open. The standalone Objective-C module has its own [Swift importer example](objc-generation.md).

## Text and bytes

Use `String` for `string` and `Data` for `bytes`, including inside a record. The binding preserves UTF-8 bytes without Unicode normalization, including embedded NUL, and copies binary data into independent values. A native provider that returns malformed UTF-8 causes the Swift call to throw `PolyGlueRuntimeError` with `POLYGLUE_INVALID_DESCRIPTOR`. [Shared IDL](../examples/native-values/messages.idl) · [Swift and C++ example](../examples/apple/values/ValuesCheck.swift) · [Build commands](../.github/workflows/swift.yml)

## Asynchronous Swift providers

An async IDL operation becomes an `async throws` requirement. Bind a `Sendable` implementation to the native context. A provider that controls UI or platform state can isolate its methods with `@MainActor`. The native adapter copies the arguments before starting the task and returns the outcome through the C ABI. C and C++ consumers can call the provider through the generated bindings.

The playback fixture creates an `AVAudioPlayer` from in-memory WAV data. A C++ caller starts and pauses it while the Swift provider stays on the main actor. It also verifies error delivery when the provider rejects a source URL. [Audio IDL](../examples/audio/playback.idl) · [Swift audio fixture](../examples/apple/audio/AudioCheck.swift) · [Build commands](../.github/workflows/swift.yml) · [AVAudioPlayer](https://developer.apple.com/documentation/avfaudio/avaudioplayer)

## Call a native async provider

Connect the owner and its native context. Use ordinary `await` for async methods. Sync methods on the same interface remain direct calls. Cancelling a Swift task requests cancellation of its native operation and surfaces `CancellationError` when cancellation wins.

```swift
let sensor = try connect(Sensor.self, using: owner, in: context)
let reading = try await sensor.calibrate(reading: Reading(sensor: 42, value: 10), offset: 2)
```

The connected interface retains its own provider ticket. Release it and await outstanding calls before closing the context. The test covers inline completion, worker-thread completion, native errors and cancellation before provider entry and while native work is pending. Run `sh examples/apple/async/check.sh` on macOS. For iOS, supply a separate build directory and a booted simulator ID. [Async IDL](../examples/native-async/operations.idl) · [Swift consumer fixture](../examples/apple/async/AsyncCheck.swift) · [Swift task cancellation](https://developer.apple.com/documentation/swift/withtaskcancellationhandler%28operation%3Aoncancel%3A%29)

## Business results

An IDL enum used as a business error conforms to `Swift.Error`, so `Result<Session, LoginError>` maps to `Swift.Result<Session, LoginError>`. Use `switch` to handle the two outcome cases. `try` handles invocation failures such as a closed context.

```swift
let outcome = try await login.login(email: "user@example.org", password: "example")
switch outcome {
case .success(let session): print(session.userId)
case .failure(let error): print(error)
}
```

Other error values use `PolyGlueResult<Success, Failure>`. A payload-free success uses `Swift.Result<Void, Failure>` for enum errors and `PolyGlueVoidResult<Failure>` for other errors. The same test command runs the synchronous and asynchronous result fixtures in both Swift and C++. [Login IDL](../examples/native-result/login.idl) · [Swift result fixture](../examples/apple/result/ResultCheck.swift)

## Optional values

An IDL `optional<T>` becomes `T?`. Pass `nil` explicitly to an operation. A generated record initializer defaults an optional field without a declared default to `nil`.

```swift
let missing = try await preferences.lookup(query: nil)
let empty = try await preferences.lookup(query: "")
```

The preferences fixture exercises optional records and tagged business results in both directions and runs with the other Swift async examples. [Preferences IDL](../examples/native-optional/preferences.idl) · [Swift fixture](../examples/apple/optional/OptionalCheck.swift)

## Scalar arrays

Swift uses `ContiguousArray<Element>` for arrays of booleans and fixed-width numbers. Returned arrays are owning Swift values. The bridge copies elements from scoped C buffers and encodes each boolean as a byte.

```swift
let numbers = try store.wide(input: [UInt64.max, 9_007_199_254_740_993])
let readings = try await store.measure(label: "x", readings: [0.5, -8])
```

Arrays can appear in record defaults, optionals and either branch of a business result. [Array IDL](../examples/native-arrays/arrays.idl) · [Swift fixture](../examples/apple/arrays/ArrayCheck.swift)

## Scalar lists

Swift maps `list<T>` to `[T]` for boolean and fixed-width numeric elements. Lists preserve order and duplicates. Optional list fields distinguish `nil` from an empty list. The bindings copy scoped native buffers into owning Swift values.

```swift
let sample = try store.echo(input: Sample(switches: [true, false, true]))
let measured = try await store.measure(input: [2, -3.5, 2])
let inspected = try store.inspect(input: nil)
```

Lists work in synchronous and asynchronous calls, records, defaults and both branches of a business result. A record can contain a list and a `ContiguousArray` of the same scalar type. [Scalar-list IDL](../examples/native-lists/scalar-lists.idl) · [Swift fixture](../examples/apple/lists/ListCheck.swift)

## Lists of text and bytes

`list<string>` maps to `[String]` and `list<bytes>` maps to `[Data]`. Calls preserve element order, duplicates, empty values and embedded NUL characters in text. An optional list distinguishes `nil` from `[]`.

```swift
let names = try await store.later(label: "x", values: ["first", "a\0b", ""])
let result = try store.check(input: [Data([0xff, 0]), Data()])
```

Swift receives owning copies. The bridge checks the native list capacity before allocating its input or provider-result snapshot. An oversized list reports `POLYGLUE_RESOURCE_EXHAUSTED`. [List IDL](../examples/native-lists/lists.idl) · [Swift fixture](../examples/apple/value-lists/ValueListCheck.swift)
