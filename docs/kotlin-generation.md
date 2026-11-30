# Generate Kotlin bindings for Android

The Kotlin backend emits immutable record models, typed interfaces and a JNI adapter for boolean, integer, floating-point, enum, flags, text, bytes, primitive list, scalar array and record contracts. It shares the C ABI and native ownership runtime used by [C and C++](native-generation.md).

Set `targets.kotlin.package` in `module.yaml` to choose the public package. When omitted, the generator uses `polyglue.generated` followed by the normalized IDL module name. The public package controls Kotlin imports, the generated directory and the JNI names. The IDL module and native contract keep their identities. The shared [enum and flags manifest](../examples/nominal/module.yaml) uses the explicit package `polyglue.example.modes_bindings`.

The example uses JDK 17, the checked-in Gradle wrapper, Android SDK 36, NDK r30 and CMake 4.1.2. Start an emulator matching the selected ABI and use its serial in the installation commands.

```bash
uv sync --locked
work="$PWD/build/android"
mkdir -p "$work"
uv run --locked polyglue generate --target kotlin --config examples/native/module.yaml --output "$work/kotlin"
uv run --locked polyglue generate --target cpp --config examples/native/module.yaml --output "$work/cpp"
uv run --locked polyglue generate --target kotlin --config examples/nominal/module.yaml --output "$work/nominal-kotlin"
uv run --locked polyglue generate --target cpp --config examples/nominal/module.yaml --output "$work/nominal-cpp"
uv run --locked polyglue generate --target kotlin --config examples/native-values/module.yaml --output "$work/values-kotlin"
uv run --locked polyglue generate --target cpp --config examples/native-values/module.yaml --output "$work/values-cpp"
uv run --locked polyglue generate --target kotlin --config examples/audio/module.yaml --output "$work/audio-kotlin"
uv run --locked polyglue generate --target cpp --config examples/audio/module.yaml --output "$work/audio-cpp"
uv run --locked polyglue generate --target kotlin --config examples/native-async/module.yaml --output "$work/async-kotlin"
uv run --locked polyglue generate --target cpp --config examples/native-async/module.yaml --output "$work/async-cpp"
uv run --locked polyglue generate --target kotlin --config examples/native-result/module.yaml --output "$work/result-kotlin"
uv run --locked polyglue generate --target cpp --config examples/native-result/module.yaml --output "$work/result-cpp"
uv run --locked polyglue generate --target kotlin --config examples/native-optional/record-defaults.yaml --output "$work/optional-kotlin"
uv run --locked polyglue generate --target cpp --config examples/native-optional/record-defaults.yaml --output "$work/optional-cpp"
uv run --locked polyglue generate --target kotlin --config examples/native-arrays/kotlin.yaml --output "$work/array-kotlin"
uv run --locked polyglue generate --target cpp --config examples/native-arrays/kotlin.yaml --output "$work/array-cpp"
examples/android/gradlew --project-dir examples/android -PpolyglueKotlinBundle="$work/kotlin" -PpolyglueCppBundle="$work/cpp" -PpolyglueNominalKotlinBundle="$work/nominal-kotlin" -PpolyglueNominalCppBundle="$work/nominal-cpp" -PpolyglueValuesKotlinBundle="$work/values-kotlin" -PpolyglueValuesCppBundle="$work/values-cpp" -PpolyglueAudioKotlinBundle="$work/audio-kotlin" -PpolyglueAudioCppBundle="$work/audio-cpp" -PpolyglueAsyncKotlinBundle="$work/async-kotlin" -PpolyglueAsyncCppBundle="$work/async-cpp" -PpolyglueResultKotlinBundle="$work/result-kotlin" -PpolyglueResultCppBundle="$work/result-cpp" -PpolyglueOptionalKotlinBundle="$work/optional-kotlin" -PpolyglueOptionalCppBundle="$work/optional-cpp" -PpolyglueArrayKotlinBundle="$work/array-kotlin" -PpolyglueArrayCppBundle="$work/array-cpp" -PpolyglueAbi=arm64-v8a assembleDebug assembleDebugAndroidTest
adb -s "$ANDROID_SERIAL" shell setprop debug.checkjni 1
adb -s "$ANDROID_SERIAL" install -r examples/android/build/outputs/apk/debug/polyglue-calculator-debug.apk
adb -s "$ANDROID_SERIAL" install -r examples/android/build/outputs/apk/androidTest/debug/polyglue-calculator-debug-androidTest.apk
adb -s "$ANDROID_SERIAL" shell am instrument -w -r polyglue.example.test/polyglue.example.CalculatorInstrumentation
```

A successful run prints `Android calculator interop passed`, `Android enum and flags interop passed`, `Android text and bytes interop passed`, `Android async playback passed`, `Android async consumer passed`, `Android business results passed`, `Android optional values passed` and `INSTRUMENTATION_CODE: -1`. The calculator checks synchronous calls in both directions, scoped calls, context closure and native-thread release. The enum and flags example checks signed enum values, masks and malformed JNI words. [Shared IDL](../examples/nominal/modes.idl)

Use `Mode.Current` or `Mode.fromRawValue(7)` for a declared enum value. Combine flags with `Access.Read or Access.Remote`. Use `Access.fromBits(bits)` to validate a raw mask, including zero. `and`, `xor` and `inv()` only produce combinations of known bits.

For a consumer project, add the generated `kotlin/` and `support/kotlin/` source directories to its Kotlin build. Add the bundled `support/CMakeLists.txt` to the native project, include `support/jni/jni-target.cmake`, compile `polyglue-kotlin.cpp` and link `PolyGlue::jni` directly into the shared JNI library. The application loads its chosen library explicitly.

Pass an explicit native context to `CalculatorBinding.bind`. The returned owner holds the provider until all owning tickets and in-flight calls have been released. Connect a native provider with `CalculatorBinding.connect(owner) { calculator -> … }`. The scoped proxy closes when the block returns or throws. A ticket obtained with `retainNativeOwner()` requires one explicit native release. Kotlin implementations must permit method calls on admitted native threads.

Complete provider teardown before unloading the native image. After stopping new work and releasing all owners, call `PolyGlueProvider.drainDeferredReleases()` from the owning JVM. The drain delivers deferred async completions and disposes of provider references on an attached JVM thread.

Physical Android devices, Android XR, desktop JVM packaging and minified builds remain open.

## Text and bytes

Use `String` for `string` and `ByteArray` for `bytes`. Strings cross JNI as strict UTF-8. Supplementary characters, decomposed Unicode and embedded NUL are preserved. An unpaired surrogate in an argument is rejected with `POLYGLUE_INVALID_ARGUMENT`. The same defect in a provider result is reported as `POLYGLUE_INVALID_DESCRIPTOR`.

A record copies a binary field when it is constructed and when the field is read. Pass a stable `ByteArray` to an operation until the call returns. A returned array owns its own data. [Shared IDL](../examples/native-values/messages.idl) · [Android interop test](../examples/android/src/androidTest/kotlin/polyglue/example/ValueChecks.kt)

## Asynchronous Kotlin providers

An async IDL operation becomes a Kotlin `suspend` function. Bind its implementation with an explicit `CoroutineScope` that has a job and a dispatcher. Add `kotlinx-coroutines-core` and include `support/kotlin-async/` once in projects that use async Kotlin bindings.

```kotlin
val owner = AudioPlayerBinding.bind(player, context, playbackScope)
```

The binding snapshots native arguments before scheduling the call. The provider runs on the supplied dispatcher. The adapter acknowledges execution when the coroutine and its child work finish. Cancel or drain the application scope before releasing the provider's resources.

The Android fixture calls the provider from an application-owned C++ thread. Kotlin prepares a WAV file with `MediaPlayer.prepareAsync()`, starts it and pauses it on the Android main thread. The fixture also checks that a cancelled scope rejects work before the player is called. [Audio IDL](../examples/audio/playback.idl) · [Android provider](../examples/audio/android/AndroidAudioPlayer.kt) · [Android MediaPlayer](https://developer.android.com/reference/android/media/MediaPlayer)

## Call a native async provider

Connect with the provider owner and its context from a suspending function. The scoped proxy exposes both synchronous and suspend methods.

```kotlin
val reading = SensorBinding.connect(owner, context) { sensor ->
    sensor.calibrate(Reading(42UL, 10), 2.toShort())
}
```

The continuation resumes on its coroutine dispatcher. Cancelling the coroutine requests cancellation of the native operation. The native provider may still be unwinding when the coroutine finishes. Drain its work before tearing down the context.

The Android fixture verifies inline and deferred results, completion from a C++ thread, runtime errors and cancellation with a late completion. [Async IDL](../examples/native-async/operations.idl) · [Android consumer](../examples/android/src/androidTest/kotlin/polyglue/example/AsyncChecks.kt)

## Business results

An IDL `Result<T, E>` becomes `PolyGlueResult<T, E>`. Handle both branches with `when`. A payload-free success uses Kotlin's `Unit` marker. Runtime failures throw `PolyGlueRuntimeError`.

```kotlin
val message = LoginServiceBinding.connect(owner, context) { login ->
    when (val outcome = login.login(email, password)) {
        is PolyGlueResult.Success -> "Signed in as ${outcome.value.userId}"
        is PolyGlueResult.Failure -> "Login failed: ${outcome.error}"
    }
}
```

The Android fixture checks typed values and business failures in both directions. [Login IDL](../examples/native-result/login.idl) · [Android fixture](../examples/android/src/androidTest/kotlin/polyglue/example/ResultChecks.kt)

## Optional values

An IDL `optional<T>` becomes `T?`. Pass `null` explicitly to an operation. A generated record constructor defaults an optional field without a declared default to `null`. Nullable binary fields preserve both absence and independent byte copies.

```kotlin
val missing = preferences.lookup(null)
val empty = preferences.lookup("")
```

The test calls the same interface from Kotlin and C++ and checks optional arguments, record fields and business result branches. [Preferences IDL](../examples/native-optional/preferences.idl) · [Android fixture](../examples/android/src/androidTest/kotlin/polyglue/example/OptionalChecks.kt)

## Scalar arrays

Use the Kotlin primitive array that matches the IDL element type. For example, `array<bool>` uses `BooleanArray`, `array<float32>` uses `FloatArray`, and `array<uint64>` uses `ULongArray`. Opt in when using the unsigned array types. [Kotlin unsigned arrays](https://kotlinlang.org/docs/unsigned-integer-types.html#unsigned-arrays-and-ranges)

```kotlin
@OptIn(ExperimentalUnsignedTypes::class)
fun roundTrip(store: Store): ULongArray {
    return store.wide(ulongArrayOf(ULong.MAX_VALUE, 9_007_199_254_740_993uL))
}
```

Calls copy the array values in both directions. A record copies its inputs and returns a fresh array on field access. An omitted field uses its declared default. An empty array and `null` remain distinct. Arrays work in synchronous calls, suspend calls and business result branches. [Shared IDL](../examples/native-arrays/arrays.idl) · [Android fixture](../examples/android/src/androidTest/kotlin/polyglue/example/ArrayChecks.kt)

## Scalar lists

Use Kotlin `List<T>` for IDL lists of booleans and fixed-width numbers. For example, `list<bool>` maps to `List<Boolean>` and `list<uint64>` to `List<ULong>`.

```kotlin
val received = store.echo(Series(exact = listOf(ULong.MAX_VALUE, 9_007_199_254_740_993uL)))
val measured = store.measure("x", listOf(-0.0, 1.5, -0.0))
```

Lists preserve order, duplicates and exact 64-bit integer values. Records and results keep read-only snapshots. An optional list distinguishes `null` from an empty list. The bindings support lists in synchronous and suspend calls with providers on either side of JNI. [IDL](../examples/native-arrays/kotlin-lists.idl) · [Android fixture](../examples/android/src/androidTest/kotlin/polyglue/example/ArrayChecks.kt)

## Lists of text and bytes

`list<string>` maps to `List<String>` and `list<bytes>` maps to `List<ByteArray>`.

```kotlin
val names = store.texts(listOf("first", "", "first"))
val record = Series(names = names, blobs = listOf(byteArrayOf(0, -1), byteArrayOf()))
val outcome = store.transfer("x", record)
```

Calls preserve Unicode, embedded NUL, duplicates and empty elements. Records and business results copy byte arrays at construction and on access. Invalid text and oversized lists report a runtime error. [IDL](../examples/native-arrays/kotlin-lists.idl) · [Android fixture](../examples/android/src/androidTest/kotlin/polyglue/example/ArrayChecks.kt)
