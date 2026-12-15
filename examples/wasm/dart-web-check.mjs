import { readdirSync } from "node:fs";
import { basename, dirname, resolve } from "node:path";

import { chromium } from "playwright";

// Runs a Dart Web program compiled to JavaScript in Chromium against the same WASM instance that JavaScript loaded, then checks from JavaScript the service Dart set. The page, the generated JavaScript module of every module and the app binary share one folder, as an app deploys them.
const [generatedPath, wasmPath, dartPath, ...modulePaths] = process.argv.slice(2).map((path) => resolve(path));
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

    await page.goto(`${origin}/app/`);
    await page.evaluate(async (generatedFile) => {
        const module = await import(`/app/${generatedFile}`);
        await module.PolyGlue.load();
        module.ServiceRegistry.set(module.Clock, { now: () => 2n ** 62n + 7n, tick: async (steps) => 2n ** 62n + 7n + BigInt(steps), checksum: (photo) => photo.size, chime: () => 0, ticks: async function* () {} });
        const script = document.createElement("script");
        script.src = "/app/main.dart.js";
        document.body.append(script);
    }, generatedFile);
    await finished;

    const now = await page.evaluate(async (generatedFile) => {
        const module = await import(`/app/${generatedFile}`);
        return module.ServiceRegistry.get(module.Clock).now().toString();
    }, generatedFile);

    if (now !== "-9223372036854775807") {
        throw new Error(`JavaScript read ${now} from the clock Dart set`);
    }

    const [ticked, refused, checksum, chimed, streamed] = await page.evaluate(async (generatedFile) => {
        const module = await import(`/app/${generatedFile}`);
        const clock = module.ServiceRegistry.get(module.Clock);
        const answer = await clock.tick(3);
        const failure = await clock.tick(-1).then(() => "resolved", (error) => error instanceof module.PolyGlueError ? error.status : String(error));
        const photo = module.PolyGlueData.copyOf(new Uint8Array([1, 2, 250]));
        const rings = [];
        const chimed = clock.chime(5, (ring) => {
            rings.push(ring);
            return ring < 2;
        });
        const ticks = [];

        for await (const tick of clock.ticks(3)) {
            ticks.push(tick);
        }

        for await (const tick of clock.ticks(1000)) {
            ticks.push(tick);

            if (tick === 2n) {
                break;
            }
        }

        const refusedTicks = await (async () => {
            try {
                for await (const tick of clock.ticks(-1)) {
                    ticks.push(tick);
                }

                return "ended";
            } catch (error) {
                return error instanceof module.PolyGlueError ? error.status : String(error);
            }
        })();
        return [answer.toString(), failure, clock.checksum(photo), `${chimed}:${rings.join(",")}`, `${ticks.join(",")}:${refusedTicks}`];
    }, generatedFile);

    if (ticked !== "-9223372036854775804" || refused !== "invalidArgument") {
        throw new Error(`JavaScript awaited ${ticked} and ${refused} from the async clock Dart set`);
    }

    if (checksum !== 253) {
        throw new Error(`The Dart clock read ${checksum} from a view JavaScript lent`);
    }

    if (chimed !== "2:0,1,2") {
        throw new Error(`The Dart clock rang ${chimed} through the JavaScript function`);
    }

    if (streamed !== "1,2,3,1,2:invalidArgument") {
        throw new Error(`JavaScript read ${streamed} from the streams of the Dart clock`);
    }

    console.log(`Dart Web and JavaScript share one WASM instance in Chromium ${browser.version()}`);
} finally {
    await browser.close();
}
