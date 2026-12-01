import { readFile } from "node:fs/promises";
import { dirname, resolve } from "node:path";
import { pathToFileURL } from "node:url";

// A compiled module that does not match the generated JavaScript must be rejected before any call reaches it.
const [generatedPath] = process.argv.slice(2);
const generated = resolve(generatedPath);
const { PolyGlueError, PolyGlueStatus, loadBindings, polyglueContract } = await import(pathToFileURL(generated));
const support = resolve(dirname(generated), "support/wasm");
const scriptVersion = /const abiVersion = (\d+);/.exec(await readFile(resolve(support, "wasm-bridge.mjs"), "utf8"));
const nativeVersion = /polyglue_wasm_has_host\(\) \? (\d+) : 0/.exec(await readFile(resolve(support, "wasm-bridge.cpp"), "utf8"));

if (scriptVersion === null || nativeVersion === null || scriptVersion[1] !== nativeVersion[1]) {
    throw new Error("The JavaScript and C++ halves of the WASM bridge declare different ABI versions");
}

const abiVersion = Number(scriptVersion[1]);

async function rejects(description, module, status) {
    try {
        await loadBindings(async () => module);
    } catch (error) {
        if (error instanceof PolyGlueError && error.status === status) {
            return;
        }

        throw new Error(`${description}: unexpected ${error}`);
    }

    throw new Error(`${description}: the module was accepted`);
}

const heap = new Uint8Array(64);
const matching = () => ({ HEAPU8: heap, _polyglue_wasm_abi: () => abiVersion, [polyglueContract.entry]: () => 0 });

await rejects("A module without the ABI export", { HEAPU8: heap }, PolyGlueStatus.IncompatibleAbi);
await rejects("A module built without the JavaScript host", { ...matching(), _polyglue_wasm_abi: () => 0 }, PolyGlueStatus.IncompatibleAbi);
await rejects("A module from another ABI version", { ...matching(), _polyglue_wasm_abi: () => abiVersion + 1 }, PolyGlueStatus.IncompatibleAbi);
await rejects("A module without linear memory", { ...matching(), HEAPU8: undefined }, PolyGlueStatus.IncompatibleAbi);
await rejects("A module compiled from another contract", { ...matching(), [polyglueContract.entry]: () => 1 }, PolyGlueStatus.IncompatibleContract);
await rejects("A module without the contract check", { ...matching(), [polyglueContract.entry]: undefined }, PolyGlueStatus.IncompatibleContract);

const shared = matching();
await loadBindings(async () => shared);
await rejects("A module attached twice", shared, PolyGlueStatus.InvalidOrigin);
console.log("WASM bridge rejections passed");
