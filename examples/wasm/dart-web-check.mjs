import { readdirSync } from "node:fs";
import { basename, dirname, resolve } from "node:path";

import { chromium } from "playwright";

// Runs a Dart Web program compiled to JavaScript in Chromium against the same WASM instance that JavaScript loaded, then checks from JavaScript the service Dart set.
const [generatedPath, compiledPath, dartPath] = process.argv.slice(2).map((path) => resolve(path));
const support = resolve(dirname(generatedPath), "support/wasm");
const compiledFile = basename(compiledPath);
const wasmFile = compiledFile.replace(/\.mjs$/, ".wasm");
const compiledRoute = `/compiled/${compiledFile}`;
const routes = new Map([
    ["/generated/polyglue-wasm.mjs", generatedPath],
    [compiledRoute, compiledPath],
    [`/compiled/${wasmFile}`, resolve(dirname(compiledPath), wasmFile)],
    ["/main.dart.js", dartPath],
]);

for (const file of readdirSync(support).filter((name) => name.endsWith(".mjs"))) {
    routes.set(`/generated/support/wasm/${file}`, resolve(support, file));
}

const origin = "http://polyglue.test";
const browser = await chromium.launch();

try {
    const page = await browser.newPage();
    await page.route("**/*", async (route) => {
        const url = new URL(route.request().url());
        const path = url.origin === origin ? routes.get(url.pathname) : undefined;

        if (url.origin === origin && url.pathname === "/") {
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

    const finished = new Promise((resolveFinished, rejectFinished) => {
        page.on("console", (message) => {
            console.log(message.text());

            if (message.text() === "Dart Web journal passed") {
                resolveFinished();
            }

            if (message.type() === "error") {
                rejectFinished(new Error(message.text()));
            }
        });
        page.on("pageerror", rejectFinished);
        setTimeout(() => rejectFinished(new Error("The Dart Web program did not finish")), 60_000);
    });

    await page.goto(origin);
    await page.evaluate(async (compiledRoute) => {
        const module = await import("/generated/polyglue-wasm.mjs");
        const { default: createModule } = await import(compiledRoute);
        const { dartWebHost } = await import("/generated/support/wasm/dart-web.mjs");
        const bindings = await module.loadBindings(createModule);
        bindings.services.set(module.Clock, { now: () => 2n ** 62n + 7n });
        globalThis.polyglueJournalModule = module;
        globalThis.polyglueJournalBindings = bindings;
        globalThis.polyglueJournal = dartWebHost(module, bindings);
        const script = document.createElement("script");
        script.src = "/main.dart.js";
        document.body.append(script);
    }, compiledRoute);
    await finished;

    const now = await page.evaluate(() => {
        const clock = globalThis.polyglueJournalBindings.services.get(globalThis.polyglueJournalModule.Clock);

        try {
            return clock.now().toString();
        } finally {
            clock.close();
        }
    });

    if (now !== "-9223372036854775807") {
        throw new Error(`JavaScript read ${now} from the clock Dart set`);
    }

    console.log(`Dart Web and JavaScript share one WASM instance in Chromium ${browser.version()}`);
} finally {
    await browser.close();
}
