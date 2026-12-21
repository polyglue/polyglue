import { mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

// A compiled module that does not match the generated JavaScript must be rejected before any call reaches it, and the app binary loads once with clear failures.
const [generatedPath] = process.argv.slice(2);
const generated = resolve(generatedPath);
const support = resolve(dirname(generated), "support/wasm");
const scriptVersion = /export const abiVersion = (\d+);/.exec(await readFile(resolve(support, "wasm-bridge.mjs"), "utf8"));
const nativeVersion = /polyglue_wasm_has_host\(\) \? (\d+) : 0/.exec(await readFile(resolve(support, "wasm-bridge.cpp"), "utf8"));

if (scriptVersion === null || nativeVersion === null || scriptVersion[1] !== nativeVersion[1]) {
    throw new Error("The JavaScript and C++ halves of the WASM bridge declare different ABI versions");
}

const abiVersion = Number(scriptVersion[1]);
const api = await import(pathToFileURL(generated));
const { PolyGlue, PolyGlueError, PolyGlueStatus } = api;
const { WasmBridge } = await import(pathToFileURL(resolve(support, "wasm-bridge.mjs")));
const { binary } = await import(pathToFileURL(resolve(support, "polyglue-binary.mjs")));
const interfaceName = Object.keys(api).find((name) => typeof api[name]?.[Symbol.for("polyglue.service")]?.bridge === "function");
// The contract stays out of the public exports, and every declaration carries it in its private codec for the modules that import it.
const polyglueContract = api[interfaceName][Symbol.for("polyglue.codec")].contract;

async function rejects(description, operation, status) {
    try {
        await operation();
    } catch (error) {
        if (error instanceof PolyGlueError && error.status === status) {
            return error;
        }

        throw new Error(`${description}: unexpected ${error}`);
    }

    throw new Error(`${description}: the call was accepted`);
}

const heap = new Uint8Array(64);
const matching = () => ({ HEAPU8: heap, _polyglue_wasm_abi: () => abiVersion, _polyglue_wasm_bind_creators: () => 0, [polyglueContract.entry]: () => 0 });
const contract = async (module) => (await WasmBridge.load(async () => module, {})).checkContract(polyglueContract);

await rejects("A module without the ABI export", () => WasmBridge.load(async () => ({ HEAPU8: heap }), {}), PolyGlueStatus.IncompatibleAbi);
await rejects("A module built without the JavaScript host", () => WasmBridge.load(async () => ({ ...matching(), _polyglue_wasm_abi: () => 0 }), {}), PolyGlueStatus.IncompatibleAbi);
await rejects("A module from another ABI version", () => WasmBridge.load(async () => ({ ...matching(), _polyglue_wasm_abi: () => abiVersion + 1 }), {}), PolyGlueStatus.IncompatibleAbi);
await rejects("A module without linear memory", () => WasmBridge.load(async () => ({ ...matching(), HEAPU8: undefined }), {}), PolyGlueStatus.IncompatibleAbi);
await rejects("A module compiled from another contract", () => contract({ ...matching(), [polyglueContract.entry]: () => 1 }), PolyGlueStatus.IncompatibleContract);
await rejects("A module without the contract check", () => contract({ ...matching(), [polyglueContract.entry]: undefined }), PolyGlueStatus.IncompatibleContract);

const shared = matching();
await WasmBridge.load(async () => shared, {});
await rejects("A module attached twice", () => WasmBridge.load(async () => shared, {}), PolyGlueStatus.InvalidOrigin);

// A call before load names its module, and a missing binary names the file.
if (interfaceName !== undefined) {
    const early = await rejects("A call before load", () => api.ServiceRegistry.contains(api[interfaceName]), PolyGlueStatus.NotReady);

    if (!early.message.includes("Call await PolyGlue.load()")) {
        throw new Error(`A call before load explains what to do: ${early.message}`);
    }
}

const folder = await mkdtemp(join(tmpdir(), "polyglue-load-"));

try {
    const missing = await rejects("A missing binary", () => PolyGlue.load(pathToFileURL(join(folder, `${binary}.wasm`))), PolyGlueStatus.MissingBinary);

    if (!missing.message.includes(`${binary}.mjs`)) {
        throw new Error(`A missing binary names its file: ${missing.message}`);
    }

    // A stand-in loader with the matching ABI proves the load rules without a compiler.
    await writeFile(join(folder, `${binary}.mjs`), `export default async (options) => ({ ...options, HEAPU8: new Uint8Array(64), _polyglue_wasm_abi: () => ${abiVersion}, _polyglue_wasm_bind_creators: () => 0, "${polyglueContract.entry}": () => 0 });\n`);
    const location = pathToFileURL(join(folder, `${binary}.wasm`));

    const bridgeSetting = await PolyGlue.load(location, { polyglueDrop() {} }).then(() => null, (error) => error);

    if (!(bridgeSetting instanceof TypeError)) {
        throw new Error("An app cannot replace a bridge setting");
    }

    const first = PolyGlue.load(location);
    const second = PolyGlue.load(location);

    if (first !== second) {
        throw new Error("Loading the same binary again returns the same promise");
    }

    await first;
    await rejects("Loading another binary", () => PolyGlue.load(pathToFileURL(join(folder, "other.wasm"))), PolyGlueStatus.InvalidState);
} finally {
    await rm(folder, { recursive: true, force: true });
}

console.log("WASM bridge rejections passed");
