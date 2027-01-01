import { cp, rm, writeFile } from "node:fs/promises";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

// Copies the parts of the pairs that the web app has, in the places they have in the project. The TypeScript host compiles there afterwards, and the Dart hosts build next to it.
const site = process.argv[2];
const pairs = fileURLToPath(new URL("..", import.meta.url));
await rm(site, { recursive: true, force: true });

for (const folder of ["generated/js", "generated/native", "generated/support/wasm", "modules/units/generated/js", "modules/roads/generated/js", "modules/rails/generated/js", "javascript", "typescript", "web/hosts"]) {
    await cp(join(pairs, folder), join(site, folder), { recursive: true });
}

for (const file of ["guest-programs.mjs", "native-host.mjs", "pairs-app.mjs", "pairs-run.mjs", "script-host.mjs"]) {
    await cp(join(pairs, "web", file), join(site, "web", file));
}

await cp(join(pairs, "web/tsconfig.json"), join(site, "tsconfig.json"));
await writeFile(join(site, "package.json"), JSON.stringify({ type: "module" }));
