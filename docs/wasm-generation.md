# Generate WebAssembly bindings

PolyGlue generates a WASM32 adapter, a JavaScript ES module and TypeScript declarations for synchronous boolean, integer, floating-point, enum, flags, text, bytes, primitive list, scalar array and record contracts. The adapter compiles the same [C/C++ support runtime](native-support.md) with Emscripten. JavaScript and C++ can both supply implementations.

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

In a consumer build, add the bundled support CMake project, include `support/wasm/wasm-target.cmake`, compile `polyglue-wasm.cpp` and link `PolyGlue::wasm`. Build an Emscripten ES module with the modularized factory, `HEAPU8`, `_malloc` and `_free` available as shown in the example. Pass that factory to `loadBindings`. Loading verifies the ABI and generated contract. The support target enables native WebAssembly exceptions so C++ failures can unwind and be translated into statuses. Call `openContext()` explicitly before binding providers.

Use `bigint` for signed and unsigned 64-bit values. Smaller integer fields use checked JavaScript numbers. Boolean fields require JavaScript boolean values. Floating-point fields use JavaScript numbers. Conversion to float32 rounds to nearest with ties to even and rejects finite overflow. Generated records are immutable, including nested records. The bridge copies values across the boundary and reacquires its memory view after a call can grow linear memory.

Use `Mode.Current` for an enum case or `Mode.fromRawValue(7)` to validate a raw number. Use `Access.combine(Access.Read, Access.Remote)` for an unsigned mask that includes bit 31 and `Access.fromBits(0)` for the empty mask. TypeScript checks the enum and mask as separate public types. JavaScript validates the numeric values in record constructors and calls. The WASM adapter rejects oversized words before narrowing to the C ABI. [Shared IDL](../examples/nominal/modes.idl) · [JavaScript fixture](../examples/wasm/nominal/interop-check.mjs) · [TypeScript fixture](../examples/wasm/nominal/types-check.mts)

Close both provider owners and connected proxies when they are no longer needed. Each proxy has an independent ticket. A context close can report that providers still own tickets. Release them and close the context again. The last provider ticket and call pin release the JavaScript callback root. Trusted native integrations can use `bindNative` and `withNativeOwner` to call consumer-supplied WASM exports. Their temporary offsets are valid only for the duration of that synchronous call.

This profile covers single-threaded WASM32. Async operations, streams, threaded modules, buffer and borrow contracts, and other browser engines remain open.

## Text and bytes

Use `string` for IDL `string` and `Uint8Array` for `bytes` in JavaScript and TypeScript. The bridge preserves leading U+FEFF, decomposed text, embedded NUL and supplementary characters. It rejects malformed UTF-8 and unpaired UTF-16 surrogates.

Binary fields copy the array at construction and on field access. Calls copy binary arguments and return independent arrays. The bridge rejects detached, out-of-bounds and shared-memory views for this value type. [Shared IDL](../examples/native-values/messages.idl) · [JavaScript and C++ example](../examples/wasm/values/interop-check.mjs) · [TypeScript example](../examples/wasm/values/types-check.mts)

## Optional values

JavaScript and TypeScript use `null` for IDL `optional<T>`. Pass it explicitly in a call. On records, supply required fields without defaults as positional arguments. Use the options object for optional fields and fields with declared defaults.

```typescript
const missing = preferences.lookup(null);
const empty = preferences.lookup("");
const selected = preferences.select(new Selection("Example", { enabled: false }));
const withDefaults = new Selection("Example");
const cleared = new Selection("Example", { biography: null, accountId: 0n });
```

Omitting `biography` uses its declared string default. Passing `null` keeps it absent. The non-nullable `accountId` uses its declared `bigint` default when omitted and accepts explicit values like `0n`. Explicit `undefined` is rejected. An optional field without a default becomes `null` when omitted.

The fixture runs both call directions in Node and Chromium and checks the declarations with `strictNullChecks` and `exactOptionalPropertyTypes`. [Preferences IDL](../examples/wasm/optional/preferences.idl) · [JavaScript checks](../examples/wasm/optional/interop-check.mjs) · [TypeScript checks](../examples/wasm/optional/types-check.mts)

## Scalar arrays

Use the typed array that matches the IDL element type. For example, `array<uint64>` maps to `BigUint64Array`, `array<float32>` to `Float32Array`, and `array<bool>` to `Uint8Array` with elements restricted to 0 and 1.

```typescript
const values = preferences.wide(new BigUint64Array([9007199254740993n]));
const selection = new Selection("Example", {
    switches: new Uint8Array([1, 0]),
    samples: new Float32Array([-0, 1.5]),
});
```

Synchronous calls copy arrays in both directions. Records snapshot array fields at construction and return a fresh copy on access. Declared defaults apply when a field is omitted. An empty array is still present in an optional field. The bridge rejects detached, out-of-bounds and shared-memory views. [Preferences fixture](../examples/wasm/optional/interop-check.mjs)

## Scalar lists

Use a JavaScript array for `list<bool>` and lists of fixed-width numbers. TypeScript declares these as `ReadonlyArray<T>`. Boolean elements are `boolean`, and 64-bit integers are `bigint`.

```typescript
const digits = preferences.sequence([18446744073709551615n, 9007199254740993n]);
const selection = new Selection("Example", { digits, decisions: [true, false], rates: [] });
```

The bridge preserves order, duplicates and empty lists and validates each element before conversion. Record fields take a snapshot at construction and give callers a fresh copy on access. Optional lists accept `null` for absence. [Preferences fixture](../examples/wasm/optional/interop-check.mjs)

## Lists of text and bytes

Use an array of strings for `list<string>` and an array of `Uint8Array` values for `list<bytes>`. TypeScript declares them as `ReadonlyArray<string>` and `ReadonlyArray<Uint8Array>`.

```typescript
const names = preferences.texts(["first", "", "first"]);
const blobs = preferences.binary([new Uint8Array([0, 255]), new Uint8Array()]);
const selection = new Selection("Example", { names, blobs });
```

Synchronous calls preserve order, duplicates, embedded NUL and empty elements. The returned lists own their elements. Records copy both the list and its byte elements at construction and on access. Optional lists distinguish `null` from `[]`. Oversized lists report `POLYGLUE_RESOURCE_EXHAUSTED`. [Preferences fixture](../examples/wasm/optional/interop-check.mjs)
