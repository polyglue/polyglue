import { readFileSync } from "node:fs";
import { basename, dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

import { chromium } from "playwright";

// Serves the app folder and the app binary to Chromium. An import map gives the page the entry of each installed package, as the package exports it.
const [binary] = process.argv.slice(2).map((path) => resolve(path));
const app = fileURLToPath(new URL(".", import.meta.url));
const origin = "http://polyglue.test";
const { dependencies } = JSON.parse(readFileSync(join(app, "package.json"), "utf8"));
const imports = {};

for (const name of Object.keys(dependencies)) {
    const { exports } = JSON.parse(readFileSync(join(app, "node_modules", name, "package.json"), "utf8"));
    imports[name] = new URL(exports["."].default, `${origin}/app/node_modules/${name}/`).href;
}

const page = `<title>Accounts</title><script type="importmap">${JSON.stringify({ imports })}</script>`;
const folders = { app, native: dirname(binary) };
const browser = await chromium.launch();

try {
    const tab = await browser.newPage();
    await tab.route("**/*", async (route) => {
        const url = new URL(route.request().url());
        const [, folder, ...path] = url.pathname.split("/");

        if (url.origin === origin && url.pathname === "/") {
            await route.fulfill({ contentType: "text/html", body: page });
            return;
        }

        if (url.origin !== origin || folders[folder] === undefined) {
            await route.abort();
            return;
        }

        const contentType = url.pathname.endsWith(".wasm") ? "application/wasm" : "text/javascript";
        await route.fulfill({ path: join(folders[folder], ...path), contentType });
    });

    await tab.goto(origin);
    await tab.evaluate(async (location) => {
        const { verifyModules } = await import("/app/verify-modules.mjs");
        await verifyModules(new URL(location, document.baseURI));
    }, `/native/${basename(binary)}`);
    console.log(`The accounts and domain packages passed in Chromium ${browser.version()}`);
} finally {
    await browser.close();
}
