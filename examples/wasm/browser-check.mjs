import { resolve } from "node:path";

import { chromium } from "playwright";

import { openSite, siteUrl } from "./site.mjs";

// Loads the app binary from its default place, as a page does when it starts, then runs the fixture. The fixture also receives the Emscripten module, to reach its test exports, and the Emscripten loader.
const [generatedPath, wasmPath, fixturePath = "examples/wasm/interop-check.mjs"] = process.argv.slice(2);
// A check can expose the garbage collector to prove that collection releases native owners.
const browser = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required", "--js-flags=--expose-gc"] });

try {
    const page = await browser.newPage();
    await openSite(page, siteUrl("examples/wasm/"));
    const urls = { support: siteUrl(resolve(wasmPath, "../../support/wasm/polyglue.mjs")), generated: siteUrl(generatedPath), loader: siteUrl(wasmPath.replace(/\.wasm$/, ".mjs")), fixture: siteUrl(fixturePath) };
    await page.evaluate(async ({ support, generated, loader, fixture }) => {
        const api = { ...(await import(support)), ...(await import(generated)) };
        const { verifyInterop } = await import(fixture);
        let wasm;
        await api.PolyGlue.load(undefined, { preRun: [(module) => (wasm = module)] });
        const { default: createModule } = await import(loader);
        await verifyInterop(api, wasm, createModule);
    }, urls);
    console.log(`WASM32 and JavaScript interop passed in Chromium ${browser.version()}`);
} finally {
    await browser.close();
}
