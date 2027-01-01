import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

// Loads the app binary through the generated bindings, as an app does when it starts, then runs the fixture. The fixture also receives the Emscripten module, to reach its test exports, the Emscripten loader and any arguments after its path.
const [generatedPath, wasmPath, fixturePath] = process.argv.slice(2);
const fixture = fixturePath ? pathToFileURL(resolve(fixturePath)) : new URL("./interop-check.mjs", import.meta.url);
const { verifyInterop } = await import(fixture);
const support = await import(pathToFileURL(resolve(wasmPath, "../../support/wasm/polyglue.mjs")));
const api = { ...support, ...(await import(pathToFileURL(resolve(generatedPath)))) };
let wasm;
await api.PolyGlue.load(pathToFileURL(resolve(wasmPath)), { preRun: [(module) => (wasm = module)] });
// A check that needs a second, independent instance creates it from the Emscripten loader next to the binary.
const { default: createModule } = await import(pathToFileURL(resolve(wasmPath).replace(/\.wasm$/, ".mjs")));
await verifyInterop(api, wasm, createModule, process.argv.slice(5));
console.log("WASM32 and JavaScript interop passed");
