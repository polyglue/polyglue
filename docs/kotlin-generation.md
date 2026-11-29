# Generate Kotlin bindings for Android

The Kotlin backend emits immutable record models, typed interfaces and a JNI adapter for synchronous boolean, integer, floating-point, enum, flags, text, bytes and record contracts. It shares the C ABI and native ownership runtime used by [C and C++](native-generation.md).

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
examples/android/gradlew --project-dir examples/android -PpolyglueKotlinBundle="$work/kotlin" -PpolyglueCppBundle="$work/cpp" -PpolyglueNominalKotlinBundle="$work/nominal-kotlin" -PpolyglueNominalCppBundle="$work/nominal-cpp" -PpolyglueValuesKotlinBundle="$work/values-kotlin" -PpolyglueValuesCppBundle="$work/values-cpp" -PpolyglueAudioKotlinBundle="$work/audio-kotlin" -PpolyglueAudioCppBundle="$work/audio-cpp" -PpolyglueAbi=arm64-v8a assembleDebug assembleDebugAndroidTest
adb -s "$ANDROID_SERIAL" shell setprop debug.checkjni 1
adb -s "$ANDROID_SERIAL" install -r examples/android/build/outputs/apk/debug/polyglue-calculator-debug.apk
adb -s "$ANDROID_SERIAL" install -r examples/android/build/outputs/apk/androidTest/debug/polyglue-calculator-debug-androidTest.apk
adb -s "$ANDROID_SERIAL" shell am instrument -w -r polyglue.example.test/polyglue.example.CalculatorInstrumentation
```

A successful run prints `Android calculator interop passed`, `Android enum and flags interop passed`, `Android text and bytes interop passed`, `Android async playback passed` and `INSTRUMENTATION_CODE: -1`. The calculator checks synchronous calls in both directions, scoped calls, context closure and native-thread release. The enum and flags example checks signed enum values, masks and malformed JNI words. [Shared IDL](../examples/nominal/modes.idl)

Use `Mode.Current` or `Mode.fromRawValue(7)` for a declared enum value. Combine flags with `Access.Read or Access.Remote`. Use `Access.fromBits(bits)` to validate a raw mask, including zero. `and`, `xor` and `inv()` only produce combinations of known bits.

For a consumer project, add the generated `kotlin/` and `support/kotlin/` source directories to its Kotlin build. Add the bundled `support/CMakeLists.txt` to the native project, include `support/jni/jni-target.cmake`, compile `polyglue-kotlin.cpp` and link `PolyGlue::jni` directly into the shared JNI library. The application loads its chosen library explicitly.

Pass an explicit native context to `CalculatorBinding.bind`. The returned owner holds the provider until all owning tickets and in-flight calls have been released. Connect a native provider with `CalculatorBinding.connect(owner) { calculator -> … }`. The scoped proxy closes when the block returns or throws. A ticket obtained with `retainNativeOwner()` requires one explicit native release. Kotlin implementations must permit method calls on admitted native threads.

Complete provider teardown before unloading the native image. After stopping new work and releasing all owners, call `PolyGlueProvider.drainDeferredReleases()` from the owning JVM. The drain allows an attached thread to dispose of any provider references whose final native release could not attach to the JVM.

Android device, Android XR, desktop JVM packaging, minified builds, and async consumption from Kotlin remain open.

## Text and bytes

Use `String` for `string` and `ByteArray` for `bytes`. Strings cross JNI as strict UTF-8. Supplementary characters, decomposed Unicode and embedded NUL are preserved. An unpaired surrogate in an argument is rejected with `PG_INVALID_ARGUMENT`. The same defect in a provider result is reported as `PG_INVALID_DESCRIPTOR`.

A record copies a binary field when it is constructed and when the field is read. Pass a stable `ByteArray` to an operation until the call returns. A returned array owns its own data. [Shared IDL](../examples/native-values/messages.idl) · [Android interop test](../examples/android/src/androidTest/kotlin/polyglue/example/ValueChecks.kt)

## Asynchronous Kotlin providers

An async IDL operation becomes a Kotlin `suspend` function. Bind its implementation with an explicit `CoroutineScope` that has a job and a dispatcher. Add `kotlinx-coroutines-core` and include `support/kotlin-async/` once in projects that use async Kotlin bindings.

```kotlin
val owner = AudioPlayerBinding.bind(player, context, playbackScope)
```

The binding snapshots native arguments before scheduling the call. The provider runs on the supplied dispatcher. The adapter acknowledges execution when the coroutine and its child work finish. Cancel or drain the application scope before releasing the provider's resources.

The Android fixture calls the provider from an application-owned C++ thread. Kotlin prepares a WAV file with `MediaPlayer.prepareAsync()`, starts it and pauses it on the Android main thread. The fixture also checks that a cancelled scope rejects work before the player is called. [Audio IDL](../examples/audio/playback.idl) · [Android provider](../examples/android/src/androidTest/kotlin/polyglue/example/AndroidAudioPlayer.kt) · [Android MediaPlayer](https://developer.android.com/reference/android/media/MediaPlayer)
