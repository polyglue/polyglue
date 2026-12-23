# Play audio from Flutter

Flutter uses the generated Dart `AudioPlayer` interface. Kotlin uses `MediaPlayer` on Android. Swift uses `AVAudioPlayer` on Apple hosts. The Dart adapter and the selected provider share one native runtime.

## Run the integration test

Use Flutter 3.50.1, CMake and Ninja. With Xcode installed, run the macOS test from the repository root.

```sh
uv sync --locked
sh examples/flutter/audio/check.sh
```

For iOS, start a simulator and pass its ID. Use a separate build directory. XCTest records the integration results there.

```sh
sh examples/flutter/audio/check.sh "$PWD/build/flutter-audio-ios" YOUR_SIMULATOR_ID
```

For Android, install the API 36 SDK and NDK `30.0.16248370`. Start an ARM64 or x86-64 emulator and use its serial from `adb devices`.

```sh
sh examples/flutter/audio/check.sh "$PWD/build/flutter-audio-android" android:emulator-5554
```

The script generates the bindings, builds the native library and stages the app. The generated `playback_flutter` plugin bundles the library. On Android, its support plugin compiles the generated Kotlin and opens the library, so JNI connects the Kotlin provider at startup. Dart calls Play and Pause through FFI, and a platform channel handles shutdown. The test checks playback, invalid input and reopening the session.

A second test registers three layers in one `PlaybackOwner` slot: C++ first, then Kotlin or Swift, then Dart. Every caller reaches the latest layer. Clearing the Dart layer leaves the slot empty instead of bringing back the hidden platform layer, so only an explicit set restores a layer. Closing the attachment that set the Dart layer clears its slot while another attachment keeps working. On Android and iOS, another test starts and ends a second Flutter engine three times. The second engine sets a `PlaybackOwner` that the first engine and the platform code call, and its end clears only that service. The Apple deployment floors are macOS 15 and iOS 18. [Playback IDL](../../audio/playback.idl) · [Cross-layer calls](../../../docs/cross-layer-calls.md)
