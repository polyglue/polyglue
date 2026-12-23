# Sign in from Flutter

The sign-in form calls the generated `LoginService`. A C++ provider posts the credentials to a loopback HTTP API. The service returns a session or a typed login error. The app uses the generated `auth_flutter` plugin, which exports the Dart API and bundles the native library.

```text
Flutter → Dart FFI → C++ LoginService → HTTP API
```

## Run the integration test

Use Flutter 3.50.1, CMake and Ninja. On macOS 15 or later, use Xcode and libcurl 7.84 or later. Run from the repository root.

```sh
uv sync --locked
sh examples/flutter/login/check.sh
```

For iOS, start a simulator and pass its ID. For Android, use the API 36 SDK, NDK `30.0.16248370` and the serial of a running ARM64 or x86-64 emulator.

```sh
sh examples/flutter/login/check.sh "$PWD/build/flutter-login-ios" YOUR_SIMULATOR_ID
sh examples/flutter/login/check.sh "$PWD/build/flutter-login-android" android:emulator-5554
```

The mobile builds fetch and verify libcurl 8.23.0 and build it for the loopback HTTP fixture. On iOS, XCTest records the integration results in the build directory. [libcurl license](https://curl.se/docs/copyright.html)

On macOS, Linux and Windows the script then runs a second entry point, [lib/restart_check.dart](lib/restart_check.dart), with `flutter run`. It sets a Dart `LoginService` in the slot, and [restart-check.py](restart-check.py) performs one full hot restart. The restart ends the isolate without `PolyGlue.close()`, so the new generation must find the slot already empty.

The test uses fictional credentials. It holds the HTTP response while the form shows its pending state. It then checks a successful login, invalid credentials, an unavailable API and a transport failure. [Login IDL](../../login/login.idl) · [C++ provider](../../login/login-provider.cpp) · [Cross-layer calls](../../../docs/cross-layer-calls.md)
