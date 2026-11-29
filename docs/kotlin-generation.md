# Generate Kotlin bindings for Android

The initial Kotlin backend emits immutable data classes, typed interfaces and a JNI adapter for synchronous boolean, integer, floating-point and record contracts. It shares the C ABI and native ownership runtime used by [C and C++](native-generation.md). The generated Kotlin files use the `polyglue.generated` package prefix followed by the normalized module name.

The example uses JDK 17, the checked-in Gradle wrapper, Android SDK 36, NDK r30 and CMake 4.1.2. Start an emulator matching the selected ABI and use its serial in the installation commands.

```bash
uv sync --locked
work="$PWD/build/android"
mkdir -p "$work"
uv run --locked polyglue generate --target kotlin --config examples/native/module.yaml --output "$work/kotlin"
uv run --locked polyglue generate --target cpp --config examples/native/module.yaml --output "$work/cpp"
examples/android/gradlew --project-dir examples/android -PpolyglueKotlinBundle="$work/kotlin" -PpolyglueCppBundle="$work/cpp" -PpolyglueAbi=arm64-v8a assembleDebug assembleDebugAndroidTest
adb -s "$ANDROID_SERIAL" shell setprop debug.checkjni 1
adb -s "$ANDROID_SERIAL" install -r examples/android/build/outputs/apk/debug/polyglue-calculator-debug.apk
adb -s "$ANDROID_SERIAL" install -r examples/android/build/outputs/apk/androidTest/debug/polyglue-calculator-debug-androidTest.apk
adb -s "$ANDROID_SERIAL" shell am instrument -w -r polyglue.example.test/polyglue.example.CalculatorInstrumentation
```

A successful run prints `Android calculator interop passed` and `INSTRUMENTATION_CODE: -1`. The Kotlin test calls the C++ provider, and the C++ test calls a Kotlin provider from an application-owned native thread. It checks the synchronous result, the error path, scoped calls, rejection after context closure and release of the last native ticket from a native thread.

For a consumer project, add the generated `kotlin/` and `support/kotlin/` source directories to its Kotlin build. Add the bundled `support/CMakeLists.txt` to the native project, include `support/jni/jni-target.cmake`, compile `polyglue-kotlin.cpp` and link `PolyGlue::jni` directly into the shared JNI library. The application loads its chosen library explicitly.

Pass an explicit native context to `CalculatorBinding.bind`. The returned owner holds the provider until all owning tickets and in-flight calls have been released. Connect a native provider with `CalculatorBinding.connect(owner) { calculator -> … }`. The scoped proxy closes when the block returns or throws. A ticket obtained with `retainNativeOwner()` requires one explicit native release. Kotlin implementations must permit method calls on admitted native threads.

Complete provider teardown before unloading the native image. After stopping new work and releasing all owners, call `PolyGlueProvider.drainDeferredReleases()` from the owning JVM. The drain allows an attached thread to dispose of any provider references whose final native release could not attach to the JVM.

This profile covers booleans, fixed-width integers, floating-point scalars, records, and synchronous instance operations. Android device, Android XR, desktop JVM packaging, minified builds, and asynchronous operations remain open.
