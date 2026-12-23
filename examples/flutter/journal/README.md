# Run the Journal Checks in Flutter Web

The Flutter app loads the journal app binary, a C++ core compiled to WebAssembly, through the generated Flutter plugins, which export the Dart Web packages. It then runs the same checks as the [Dart Web journal sample](../../dart/web) and shows the result.

The app is also the browser variant of the three-layer sample. C++, a JavaScript module of the page and Dart set one `PageOwner` slot in turn. A reference taken before the first set reaches the latest layer, and clearing the Dart layer leaves the slot empty instead of bringing back the hidden JavaScript layer.

```text
Flutter Web → Dart Web → JavaScript bundle → C++ in WebAssembly
```

## Run the Browser Check

Use Flutter 3.50.1, CMake, Emscripten 7.0.1 and Node.js with the Playwright Chromium shell. Run from the repository root.

```sh
uv sync --locked
npm ci --prefix examples/wasm --ignore-scripts --no-audit --no-fund
examples/wasm/node_modules/.bin/playwright install --only-shell chromium
sh examples/flutter/journal/check.sh
```

The script generates the bindings, builds the app binary with Emscripten and builds the app with `flutter build web --no-web-resources-cdn`. Before the build, it copies the binary, its loader and the JavaScript module of each module into the `web` folder of the app, which Flutter serves next to the page. Then Chromium opens the page and waits for the line the app prints after its checks. [Journal IDL](../../dart/web/journal.idl) · [Journal checks](../../dart/web/app/lib/journal_checks.dart) · [Dart Web](../../../docs/languages/dart.md#-dart-web)
