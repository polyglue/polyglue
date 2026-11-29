import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

const [generatedPath, compiledPath, fixturePath] = process.argv.slice(2);
const fixture = fixturePath ? pathToFileURL(resolve(fixturePath)) : new URL("./interop-check.mjs", import.meta.url);
const { verifyInterop } = await import(fixture);
const bindings = await import(pathToFileURL(resolve(generatedPath)));
const { default: createModule } = await import(pathToFileURL(resolve(compiledPath)));
await verifyInterop(createModule, bindings);
console.log("WASM32 and JavaScript interop passed");
