import { cp, mkdir, rm, writeFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";
import { join } from "node:path";

// Lays out the web app that both runners load: the generated modules and the classes of the app as packages, the hosts, and the app binary. The TypeScript host compiles there afterwards, and the Dart host next to it.
const [bundles, binaries, site] = process.argv.slice(2);
const pairs = fileURLToPath(new URL("..", import.meta.url));
await rm(site, { recursive: true, force: true });

for (const module of ["units", "roads", "rails", "pairs"]) {
  // Dart loads the module that carries the representations from the folder of the binary.
  await cp(join(bundles, `wasm-${module}`, `${module}.mjs`), join(site, `${module}.mjs`));
  const folder = join(site, "node_modules", module);
  await cp(join(bundles, `js-${module}`), folder, { recursive: true });
  await writeFile(join(folder, "package.json"), JSON.stringify({ name: module, type: "module", exports: `./${module}.mjs` }));
}

await cp(join(bundles, "wasm-pairs/support/wasm"), join(site, "support/wasm"), { recursive: true });
await cp(join(pairs, "web/hosts"), join(site, "node_modules/hosts"), { recursive: true });
await cp(join(pairs, "javascript"), join(site, "javascript"), { recursive: true });
await cp(join(pairs, "typescript"), join(site, "typescript"), { recursive: true });
await mkdir(join(site, "web"));

for (const file of ["guest-programs.mjs", "native-host.mjs", "pairs-app.mjs", "pairs-run.mjs", "script-host.mjs"]) {
  await cp(join(pairs, "web", file), join(site, "web", file));
}

for (const file of ["pairs_native.mjs", "pairs_native.wasm"]) {
  await cp(join(binaries, file), join(site, file));
}

await cp(join(pairs, "web/tsconfig.json"), join(site, "tsconfig.json"));
await writeFile(join(site, "package.json"), JSON.stringify({ type: "module" }));
