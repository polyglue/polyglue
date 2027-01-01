# Dart Login With a C++ HTTP Provider

Dart awaits a generated `LoginService`. The C++ provider sends an HTTP request to a loopback API on one application-owned worker. The test holds the API response to check that the Dart isolate can keep processing events. Use the fictional credentials in the fixture.

## Run Locally

Use Dart, CMake, a C++20 compiler and libcurl 7.84 or later. Run these commands from the repository root on Linux or macOS.

```bash
uv sync --locked
work="$PWD/build/dart-login"
uv run --locked polyglue support --config examples/login/module.yaml
uv run --locked polyglue generate --config examples/login/module.yaml --target dart
uv run --locked polyglue generate --config examples/login/module.yaml --target cpp
cmake -S examples/login -B "$work" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work" --parallel
cd examples/login
dart pub get --offline --enforce-lockfile
# The Dart support opens the app binary by its name: libauth.so on Linux and the auth framework on macOS.
export LD_LIBRARY_PATH="$work" DYLD_FRAMEWORK_PATH="$work"
dart compile exe login_check.dart -o "$work/login-check"
"$work/login-check"
```

On Linux, `dart run login_check.dart` works too. On macOS, only the compiled program finds the framework, because macOS ignores `DYLD_FRAMEWORK_PATH` for the `dart` command.

The test checks HTTP 200 with a session, 401 and 503 as typed business failures, and a closed server as a transport failure. The worker holds one active request and at most one queued request. A third concurrent request returns `PolyGlueStatus.schedulerRejected`. The app waits for its futures and joins the worker before it releases the provider and closes PolyGlue. [Shared IDL](login.idl) · [Layer integration guide](../../docs/cross-layer-calls.md)
