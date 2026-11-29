# Sign in from Flutter

The sign-in form calls the generated `LoginService`. A C++ provider posts the credentials to a loopback HTTP API. The service returns a session or a typed login error.

```text
Flutter → Dart FFI → C++ LoginService → HTTP API
```

## Run the integration test

Use macOS 15 or later, Flutter 3.50.1, Xcode, CMake, Ninja and libcurl 7.84 or later. From the repository root, run the following commands.

```sh
uv sync --locked
sh examples/flutter/login/check.sh
```

The test uses fictional credentials. It holds the HTTP response while the form shows its pending state. It then checks a successful login, invalid credentials, an unavailable API and a transport failure. [Login IDL](../../login/login.idl) · [C++ provider](../../login/login-provider.cpp) · [Cross-layer calls](../../../docs/cross-layer-calls.md)
