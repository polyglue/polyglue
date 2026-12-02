# Dart login with a C++ HTTP provider

Dart awaits a generated `LoginService`. The C++ provider sends an HTTP request to a loopback API on one application-owned worker. The test holds the API response to check that the Dart isolate can keep processing events. Use the fictional credentials in the fixture.

## Run locally

Use Dart, CMake, a C++20 compiler and libcurl 7.84 or later. Run these commands from the repository root on Linux or macOS.

```bash
uv sync --locked
work="$PWD/build/dart-login"
mkdir -p "$work/app/bin" "$work/app/lib"
uv run --locked polyglue generate --target dart --config examples/login/module.yaml --output "$work/bundle"
uv run --locked polyglue generate --target cpp --config examples/login/module.yaml --output "$work/cpp"
cmake -S examples/login -B "$work/native" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel
cp examples/login/pubspec.yaml examples/login/pubspec.lock "$work/app/"
cp examples/login/login_check.dart "$work/app/bin/"
cp examples/login/login_session.dart "$work/app/lib/"
cd "$work/app"
dart pub get --offline --enforce-lockfile
# The Dart support opens the app binary by its name: libauth_native.so on Linux and the auth_native framework on macOS.
export LD_LIBRARY_PATH="$work/native" DYLD_FRAMEWORK_PATH="$work/native"
dart run bin/login_check.dart
dart compile exe bin/login_check.dart -o login-check
./login-check
```

The test checks HTTP 200 with a session, 401 and 503 as typed business failures, and a closed server as a transport failure. The worker holds one active request and at most one queued request. A third concurrent request returns `POLYGLUE_SCHEDULER_REJECTED`. The app waits for its futures and joins the worker before it releases the provider and closes PolyGlue. [Shared IDL](login.idl) · [Layer integration guide](../../docs/cross-layer-calls.md)
