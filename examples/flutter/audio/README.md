# Play audio from Flutter

Flutter uses the generated Dart `AudioPlayer` interface. The Swift provider plays and pauses a local tone on the main actor. Both adapters link to one native runtime. A Flutter build hook packages the library as an Apple framework.

## Run the integration test

Use Flutter 3.50.1, Xcode, CMake and Ninja. From the repository root, run the macOS test.

```sh
uv sync --locked
sh examples/flutter/audio/check.sh
```

For iOS, start a simulator and pass its ID. Use a separate build directory for the simulator.

```sh
sh examples/flutter/audio/check.sh "$PWD/build/flutter-audio-ios" YOUR_SIMULATOR_ID
```

The script generates the Dart and Swift bindings, builds the native library, and stages the app under the build directory. The test uses the Play and Pause buttons and checks that an invalid source reports an error. The sample runs on macOS 15 or later and on the iOS 18 or later simulator. [Playback IDL](../../audio/playback.idl) · [Cross-layer calls](../../../docs/cross-layer-calls.md)
