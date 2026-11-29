import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

import { verifyInterop } from "./interop-check.mjs";

const [generatedPath, compiledPath] = process.argv.slice(2);
const bindings = await import(pathToFileURL(resolve(generatedPath)));
const { default: createModule } = await import(pathToFileURL(resolve(compiledPath)));
await verifyInterop(createModule, bindings);
console.log("WASM32 and JavaScript interop passed");
