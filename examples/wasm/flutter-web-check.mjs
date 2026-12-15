import { existsSync, statSync } from "node:fs";
import { extname, resolve, sep } from "node:path";

import { chromium } from "playwright";

// Opens a Flutter Web build in Chromium from its folder, with the app binary and the generated JavaScript modules next to the page, and waits for the line the app prints after its checks.
const site = resolve(process.argv[2]);
const origin = "http://polyglue.test";
const types = new Map([[".html", "text/html"], [".js", "text/javascript"], [".mjs", "text/javascript"], [".json", "application/json"], [".wasm", "application/wasm"], [".png", "image/png"], [".otf", "font/otf"], [".ttf", "font/ttf"], [".frag", "text/plain"], [".bin", "application/octet-stream"]]);
const browser = await chromium.launch();

try {
    const page = await browser.newPage();
    await page.route("**/*", async (route) => {
        const url = new URL(route.request().url());
        const relative = url.pathname === "/" ? "index.html" : decodeURIComponent(url.pathname.slice(1));
        const path = resolve(site, relative);
        const served = url.origin === origin && path.startsWith(site + sep) && existsSync(path) && statSync(path).isFile();

        if (!served) {
            await route.abort();
            return;
        }

        await route.fulfill({ path, contentType: types.get(extname(path)) ?? "application/octet-stream" });
    });

    const finished = new Promise((resolveFinished, rejectFinished) => {
        page.on("console", (message) => {
            console.log(message.text());

            if (message.text() === "Flutter Web journal passed") {
                resolveFinished();
            }

            if (message.text().startsWith("Flutter Web journal failed")) {
                rejectFinished(new Error(message.text()));
            }
        });
        page.on("pageerror", rejectFinished);
        setTimeout(() => rejectFinished(new Error("The Flutter Web app did not finish its checks")), 120_000);
    });

    await page.goto(`${origin}/`);
    await finished;
    await page.waitForFunction(() => document.querySelector("flt-glass-pane, flutter-view") !== null);
    console.log(`Flutter Web ran the journal checks in Chromium ${browser.version()}`);
} finally {
    await browser.close();
}
