import { existsSync } from "node:fs";
import { relative, resolve, sep } from "node:path";
import { fileURLToPath } from "node:url";

const origin = "http://polyglue.test";
const root = fileURLToPath(new URL("../..", import.meta.url));

// The address of a file or folder of the repository on the test site.
export function siteUrl(path) {
    const place = relative(root, resolve(path)).split(sep).join("/");
    return `${origin}/${place}${path.endsWith("/") ? "/" : ""}`;
}

// Serves the repository to a page, so the generated modules, the support folder and the native folder keep the relative places they have on disk. The page itself is an empty document at the given address, which ends with a slash.
export async function openSite(page, address) {
    await page.route("**/*", async (route) => {
        const url = new URL(route.request().url());

        if (url.href === address) {
            await route.fulfill({ contentType: "text/html", body: "<title>PolyGlue check</title><body></body>" });
            return;
        }

        const path = resolve(root, `.${url.pathname}`);

        if (url.origin !== origin || !existsSync(path)) {
            await route.abort();
            return;
        }

        await route.fulfill({ path, contentType: path.endsWith(".wasm") ? "application/wasm" : "text/javascript" });
    });
    await page.goto(address);
}
