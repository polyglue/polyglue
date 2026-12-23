import { writeFile } from "node:fs/promises";
import { join } from "node:path";

import { chromium } from "playwright";

// Runs the pairs of a built site in Chromium and writes the passed cases.
const [site, output] = process.argv.slice(2);
const origin = "http://polyglue.test";
const modules = ["units", "roads", "rails", "pairs"];
// The page resolves the packages by name, as a bundler does.
const imports = { ...Object.fromEntries(modules.map((name) => [name, `/node_modules/${name}/${name}.mjs`])), "hosts/": "/node_modules/hosts/" };
const page = `<!doctype html><title>PolyGlue pairs</title><body><script type="importmap">${JSON.stringify({ imports })}</script>`;
const browser = await chromium.launch();

try {
  const tab = await browser.newPage();
  tab.on("console", (message) => console.log(message.text()));
  tab.on("pageerror", (error) => console.error(error));
  await tab.route("**/*", async (route) => {
    const { origin: source, pathname } = new URL(route.request().url());

    if (source !== origin) {
      await route.abort();
    } else if (pathname === "/") {
      await route.fulfill({ contentType: "text/html", body: page });
    } else {
      await route.fulfill({ path: join(site, pathname), contentType: pathname.endsWith(".wasm") ? "application/wasm" : "text/javascript" });
    }
  });
  await tab.goto(origin);
  const lines = await tab.evaluate(async () => {
    const { runPairs } = await import("/web/pairs-app.mjs");
    const { GuestPrograms } = await import("/web/guest-programs.mjs");
    return runPairs("/pairs_native.wasm", GuestPrograms.launchers);
  });
  await writeFile(output, lines.map((line) => `${line}\n`).join(""));
  console.log(`${lines.length} cases passed in Chromium ${browser.version()}`);
} finally {
  await browser.close();
}
