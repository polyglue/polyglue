# Call services across application layers

Define the service in IDL, generate the bindings, and connect a typed interface to its implementation when the app starts. In the native Flutter design, Dart enters the shared C ABI through FFI. A C++ implementation handles the call directly. A Kotlin or Swift implementation handles it through the corresponding platform adapter.

## 🔐 LoginService in C++

Implement the login flow in C++ and reuse it on Android and iOS. The service sends the credentials to your HTTP API, interprets the response and returns a typed outcome. HTTP and JSON handling stay inside the C++ implementation.

```text
module auth;

record Session {
    userId: string;
}

enum LoginError {
    InvalidCredentials = 1,
    Unavailable = 2,
}

interface LoginService {
    async login(email: string, password: string): Result<Session, LoginError>;
}
```

```dart
final outcome = await loginService.login(email, password);
```

On Android and iOS the call follows the same path.

```text
Flutter/Dart → FFI → C ABI → C++ LoginService → HTTP API
```

The platform plugin can load the native library and supply the provider reference at startup. The same C++ provider serves both apps. It uses asynchronous HTTP or runs blocking HTTP work on an application-owned executor. The result returns to the Dart isolate that started the call. [Execution and thread rules](../PROJECT.md#1477-blocking-native-http-from-a-host-owned-worker-concrete-usage)

The runnable Dart Native example starts a loopback HTTP API and calls it through the generated C++ provider. The application owns one worker with a bounded queue. The test holds the response open while Dart continues processing events. [HTTP login example](../examples/login/README.md)

## 🎵 AudioPlayer in Kotlin or Swift

Define one playback interface for Flutter. The Android example implements it in Kotlin with MediaPlayer. The Apple example implements it in Swift with AVAudioPlayer. Each implementation owns its player and runs playback commands on the executor required by its platform API. [Android playback](https://developer.android.com/reference/android/media/MediaPlayer) · [Apple playback](https://developer.apple.com/documentation/avfaudio/avaudioplayer)

```text
module playback;

interface AudioPlayer {
    async play(url: string): void;
    async pause(): void;
}
```

```dart
await audioPlayer.play(trackUrl);
// In the pause button handler.
await audioPlayer.pause();
```

The app supplies the corresponding provider on each platform. Dart uses the same generated interface on both.

```text
Android   Flutter/Dart → FFI → C ABI → JNI → Kotlin AudioPlayer
iOS       Flutter/Dart → FFI → C ABI → Apple adapter → Swift AudioPlayer
```

The Flutter audio sample runs this path with Swift on macOS and the iOS simulator. The same Dart screen plays and pauses a generated tone. [Flutter audio example](../examples/flutter/audio/README.md)

The runtime routes commands to the chosen provider. Audio stays in the platform player. In this contract, `await play` waits for the player to handle the command. Playback can continue after the call returns. A C++ caller can also use the connected audio provider through its generated binding.

## 🔌 Connect the services at startup

1. Generate Dart and C/C++ bindings from each service's IDL. Generate the Kotlin and Swift bindings for the platform audio providers.
2. Initialize an explicit native context and attach the participating runtimes to it. Bind the C++ login provider and the platform's audio provider. Give Dart a typed connection to each provider.
3. Pass `LoginService` to the Flutter sign-in flow and `AudioPlayer` to the playback controls. At shutdown, stop new calls, drain pending work and release providers and attachments before disposing of the context.

A direct provider reference works when the implementation is chosen at startup. The typed registry design also supports selecting providers dynamically. [Three-layer registry example](../PROJECT.md#158-three-layer-application-example)

Flutter Web uses JS interop and can share the typed contracts with browser-compatible providers. [Flutter integration contract](../PROJECT.md#1613-flutter-integration-target)

## 🧪 Current coverage

These snippets describe the intended Flutter APIs. Dart Native ↔ C++, Kotlin ↔ C++ and Swift ↔ C++ have separate executable synchronous fixtures. Dart Native can await generated C and C++ providers, including for text, bytes and record results. The Dart Native login fixture calls a C++ provider over HTTP. The Android and Apple fixtures play and pause audio through generated Kotlin and Swift providers. The Flutter audio sample runs on Apple hosts. Flutter Android playback and the Flutter login flow remain open. [Android audio fixture](../examples/android/src/androidTest/kotlin/polyglue/example/AudioChecks.kt) · [Apple audio fixture](../examples/apple/audio/AudioCheck.swift) · [Dart](dart-generation.md) · [Kotlin](kotlin-generation.md) · [Swift](swift-generation.md) · [Native async operations](native-generation.md#c-async-operations)
