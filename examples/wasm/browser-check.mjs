import { readdirSync } from "node:fs";
import { basename, dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";

import { chromium } from "playwright";

const [generatedPath, compiledPath, fixturePath] = process.argv.slice(2).map((path) => resolve(path));
const support = resolve(dirname(generatedPath), "support/wasm");
const compiledFile = basename(compiledPath);
const wasmFile = compiledFile.replace(/\.mjs$/, ".wasm");
const compiledRoute = `/compiled/${compiledFile}`;
const routes = new Map([
    ["/generated/bindings.mjs", generatedPath],
    ["/generated/support/wasm/byte-values.mjs", resolve(support, "byte-values.mjs")],
    ["/generated/support/wasm/polyglue-date.mjs", resolve(support, "polyglue-date.mjs")],
    ["/generated/support/wasm/polyglue-error.mjs", resolve(support, "polyglue-error.mjs")],
    ["/generated/support/wasm/polyglue-status.mjs", resolve(support, "polyglue-status.mjs")],
    ["/generated/support/wasm/polyglue-timestamp.mjs", resolve(support, "polyglue-timestamp.mjs")],
    ["/generated/support/wasm/wasm-bridge.mjs", resolve(support, "wasm-bridge.mjs")],
    ["/generated/support/wasm/word-values.mjs", resolve(support, "word-values.mjs")],
    [compiledRoute, compiledPath],
    [`/compiled/${wasmFile}`, resolve(dirname(compiledPath), wasmFile)],
    ["/interop-check.mjs", fixturePath ?? fileURLToPath(new URL("./interop-check.mjs", import.meta.url))],
]);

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
    await page.evaluate(async (compiledRoute) => {
        const bindings = await import("/generated/bindings.mjs");
        const { default: createModule } = await import(compiledRoute);
        const { verifyInterop } = await import("/interop-check.mjs");
        await verifyInterop(createModule, bindings);
    }, compiledRoute);
    console.log(`WASM32 and JavaScript interop passed in Chromium ${browser.version()}`);
} finally {
    await browser.close();
}
