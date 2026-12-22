import { readdirSync } from "node:fs";
import { basename, dirname, resolve } from "node:path";

import { chromium } from "playwright";

// Serves a Dart Web program compiled to JavaScript to Chromium. The page, the generated JavaScript module of every module and the app binary share one folder, as an app deploys them.
export async function openDartPage(paths, run) {
    const [generatedPath, wasmPath, dartPath, ...modulePaths] = paths.map((path) => resolve(path));
    const support = resolve(dirname(generatedPath), "support/wasm");
    const generatedFile = basename(generatedPath);
    const wasmFile = basename(wasmPath);
    const loaderFile = wasmFile.replace(/\.wasm$/, ".mjs");
    const routes = new Map([
        [`/app/${generatedFile}`, generatedPath],
        [`/app/${wasmFile}`, wasmPath],
        [`/app/${loaderFile}`, resolve(dirname(wasmPath), loaderFile)],
        ["/app/main.dart.js", dartPath],
        ...modulePaths.map((path) => [`/app/${basename(path)}`, path]),
    ]);

    for (const file of readdirSync(support).filter((name) => name.endsWith(".mjs"))) {
        routes.set(`/app/support/wasm/${file}`, resolve(support, file));
    }

    const origin = "http://polyglue.test";
    const browser = await chromium.launch();

    try {
        const page = await browser.newPage();
        await page.route("**/*", async (route) => {
            const url = new URL(route.request().url());
            const path = url.origin === origin ? routes.get(url.pathname) : undefined;

            if (url.origin === origin && url.pathname === "/app/") {
                await route.fulfill({ contentType: "text/html", body: "<title>PolyGlue Dart Web check</title><body></body>" });
                return;
            }

            if (path === undefined) {
                await route.abort();
                return;
            }

            const contentType = path.endsWith(".wasm") ? "application/wasm" : "text/javascript";
            await route.fulfill({ path, contentType });
        });
        await page.goto(`${origin}/app/`);
        await run(page, generatedFile, browser.version());
    } finally {
        await browser.close();
    }
}

// Starts the Dart program and waits until it prints its success line. A console error or an uncaught failure fails the check.
export async function runDartProgram(page, success) {
    const finished = new Promise((resolveFinished, rejectFinished) => {
        page.on("console", (message) => {
            console.log(message.text());

            if (message.text() === success) {
                resolveFinished();
            }

            if (message.type() === "error") {
                rejectFinished(new Error(message.text()));
            }
        });
        page.on("pageerror", rejectFinished);
        setTimeout(() => rejectFinished(new Error("The Dart Web program did not finish")), 60_000).unref();
    });

    await page.evaluate(() => {
        const script = document.createElement("script");
        script.src = "/app/main.dart.js";
        document.body.append(script);
    });
    await finished;
}
