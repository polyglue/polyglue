# Generate WebAssembly bindings

PolyGlue generates a WASM32 adapter, a JavaScript ES module and TypeScript declarations for synchronous boolean, integer, floating-point and record contracts. The adapter compiles the same [C/C++ support runtime](native-support.md) with Emscripten. JavaScript and C++ can both supply implementations.

Activate Emscripten 7.0.1 before configuring the sample. Use Node.js 26 for the test commands.

```bash
uv sync --locked
work="$PWD/build/wasm"
mkdir -p "$work"
uv run --locked polyglue generate --target wasm --config examples/wasm/module.yaml --output "$work/bundle"
emcmake cmake -S examples/wasm -B "$work/native" -DPOLYGLUE_WASM_BUNDLE="$work/bundle" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel
node examples/wasm/node-check.mjs "$work/bundle/polyglue-wasm.mjs" "$work/native/arithmetic-wasm.mjs"
npm ci --prefix examples/wasm --ignore-scripts --no-audit --no-fund
cp examples/wasm/types-check.mts "$work/types-check.mts"
examples/wasm/node_modules/.bin/tsc --strict --noEmit --target ES2022 --module NodeNext "$work/types-check.mts"
examples/wasm/node_modules/.bin/playwright install --only-shell chromium
node examples/wasm/browser-check.mjs "$work/bundle/polyglue-wasm.mjs" "$work/native/arithmetic-wasm.mjs"
```

In a consumer build, add the bundled support CMake project, include `support/wasm/wasm-target.cmake`, compile `polyglue-wasm.cpp` and link `PolyGlue::wasm`. Build an Emscripten ES module with the modularized factory, `HEAPU8`, `_malloc` and `_free` available as shown in the example. Pass that factory to `loadBindings`. Loading verifies the ABI and generated contract. Call `openContext()` explicitly before binding providers.

Use `bigint` for signed and unsigned 64-bit values. Smaller integer fields use checked JavaScript numbers. Boolean fields require JavaScript boolean values. Floating-point fields use JavaScript numbers. Conversion to float32 rounds to nearest with ties to even and rejects finite overflow. Generated records are immutable, including nested records. The bridge copies values across the boundary and reacquires its memory view after a call can grow linear memory.

Close both provider owners and connected proxies when they are no longer needed. Each proxy has an independent ticket. A context close can report that providers still own tickets. Release them and close the context again. The last provider ticket and call pin release the JavaScript callback root. Trusted native integrations can use `bindNative` and `withNativeOwner` to call consumer-supplied WASM exports. Their temporary offsets are valid only for the duration of that synchronous call.

This profile covers single-threaded WASM32. Async operations, streams, threaded modules, buffer and borrow contracts, and other browser engines remain open.
