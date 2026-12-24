import { openDartPage, runDartProgram } from "./dart-web-page.mjs";

// Runs a Dart Web program in Chromium against the same WASM instance that JavaScript loaded, then checks from JavaScript the service Dart set.
await openDartPage(process.argv.slice(2), async (page, generatedFile, version) => {
    await page.evaluate(async (generatedFile) => {
        const module = await import(`/app/${generatedFile}`);
        await module.PolyGlue.load();
        // Sends one tick and then waits forever, until its reader leaves and the source is returned.
        globalThis.returnedSources = 0;
        globalThis.waitingTicks = () => {
            let sent = false;
            return {
                [Symbol.asyncIterator]: () => ({
                    next: () => {
                        if (sent) {
                            return new Promise(() => {});
                        }

                        sent = true;
                        return Promise.resolve({ done: false, value: 1n });
                    },
                    return: () => {
                        globalThis.returnedSources += 1;
                        return Promise.resolve({ done: true, value: undefined });
                    },
                }),
            };
        };
        module.ServiceRegistry.set(module.Clock, { now: () => 2n ** 62n + 7n, tick: async (steps) => 2n ** 62n + 7n + BigInt(steps), checksum: (photo) => photo.size, chime: () => 0, ticks: globalThis.waitingTicks });
    }, generatedFile);
    await runDartProgram(page, "Dart Web journal passed");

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

    const closed = await page.evaluate(async (generatedFile) => {
        const module = await import(`/app/${generatedFile}`);
        const { ServiceRegistry, Clock, PageOwner } = module;
        const owner = ServiceRegistry.get(PageOwner).owner();
        ServiceRegistry.set(Clock, { now: () => 5n, tick: async () => 5n, checksum: () => 0, chime: () => 0, ticks: globalThis.waitingTicks });
        await globalThis.closeDart();

        // The producer learns on a later turn that its reader left.
        for (const deadline = Date.now() + 5000; globalThis.returnedSources < 2 && Date.now() < deadline;) {
            await new Promise((resolve) => setTimeout(resolve, 10));
        }

        return `${owner}:${ServiceRegistry.contains(PageOwner)}:${ServiceRegistry.contains(Clock) && ServiceRegistry.get(Clock).now()}:${globalThis.returnedSources}`;
    }, generatedFile);

    if (closed !== "Dart:false:5:2") {
        throw new Error(`Closing Dart left ${closed} instead of clearing only the service it still holds and returning the sources of the cancelled stream and of the one it still read`);
    }

    console.log(`Dart Web and JavaScript share one WASM instance in Chromium ${version}`);
});
