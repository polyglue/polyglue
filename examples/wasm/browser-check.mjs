import { readdirSync } from "node:fs";
import { basename, dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";

import { chromium } from "playwright";

// The page serves the generated module with its support and the app binary in one folder, so PolyGlue.load finds the binary next to the generated JavaScript.
const [generatedPath, wasmPath, fixturePath] = process.argv.slice(2).map((path) => resolve(path));
const support = resolve(dirname(generatedPath), "support/wasm");
const generatedFile = basename(generatedPath);
const wasmFile = basename(wasmPath);
const loaderFile = wasmFile.replace(/\.wasm$/, ".mjs");
const routes = new Map([
    [`/generated/${generatedFile}`, generatedPath],
    [`/generated/${wasmFile}`, wasmPath],
    [`/generated/${loaderFile}`, resolve(dirname(wasmPath), loaderFile)],
    ["/interop-check.mjs", fixturePath ?? fileURLToPath(new URL("./interop-check.mjs", import.meta.url))],
]);

for (const file of readdirSync(support).filter((name) => name.endsWith(".mjs"))) {
    routes.set(`/generated/support/wasm/${file}`, resolve(support, file));
}

// The generated module imports the classes the IDL names and the adapters of external types from modules the app keeps next to it, and those modules import the generated module by its own name.
for (const file of readdirSync(dirname(generatedPath)).filter((name) => name.endsWith(".mjs") && name !== generatedFile)) {
    routes.set(`/generated/${file}`, resolve(dirname(generatedPath), file));
}

// A fixture may import modules next to it, so every module in its folder is served beside it.
if (fixturePath !== undefined) {
    for (const file of readdirSync(dirname(fixturePath)).filter((name) => name.endsWith(".mjs") && name !== basename(fixturePath))) {
        routes.set(`/${file}`, resolve(dirname(fixturePath), file));
    }
}
const origin = "http://polyglue.test";
// A check can expose the garbage collector to prove that collection releases native owners.
const browser = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required", "--js-flags=--expose-gc"] });

try {
    const page = await browser.newPage();
    await page.route("**/*", async (route) => {
        const url = new URL(route.request().url());

        if (url.origin !== origin) {
            await route.abort();
            return;
        }

        if (url.pathname === "/") {
            await route.fulfill({ contentType: "text/html", body: "<title>PolyGlue WASM check</title>" });
            return;
        }

        const path = routes.get(url.pathname);

        if (path === undefined) {
            await route.abort();
            return;
        }

        const contentType = path.endsWith(".wasm") ? "application/wasm" : "text/javascript";
        await route.fulfill({ path, contentType });
    });

    await page.goto(origin);
    const files = { generatedFile, loaderFile };
    await page.evaluate(async ({ generatedFile, loaderFile }) => {
        const api = await import(`/generated/${generatedFile}`);
        const { verifyInterop } = await import("/interop-check.mjs");
        let wasm;
        await api.PolyGlue.load(undefined, { preRun: [(module) => (wasm = module)] });
        const { default: createModule } = await import(`/generated/${loaderFile}`);
        await verifyInterop(api, wasm, createModule);
    }, files);
    console.log(`WASM32 and JavaScript interop passed in Chromium ${browser.version()}`);
} finally {
    await browser.close();
}
