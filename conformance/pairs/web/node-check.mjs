import { writeFile } from "node:fs/promises";
import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

// Runs the pairs of a built site in Node and writes the passed cases.
const [site, output] = process.argv.slice(2);
const { runPairs } = await import(pathToFileURL(resolve(site, "web/pairs-app.mjs")));
const lines = await runPairs(pathToFileURL(resolve(site, "generated/native/pairs.wasm")));
await writeFile(output, lines.map((line) => `${line}\n`).join(""));
console.log(`${lines.length} cases passed in Node ${process.version}`);
