import { failureMessage } from "./failure.mjs";
import { binary } from "./polyglue-binary.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { WasmMemory } from "./wasm-memory.mjs";

// The version of polyglue/wire.h and wasm-host.cpp that these scripts are written for.
const version = 10;

// The hosts of the page by their address.
const hosts = new Map();

// The one app binary of the page, which JavaScript and Dart Web share, and the promise of its load.
let current = null;

function failure(status, message) {
    return new PolyGlueError(status, { operation: "", phase: "load", message });
}

// Loads the app binary once. A relative location resolves against the folder above the support folder, and the default is the binary in the native folder there. Loading the same binary again returns the promise of the first load.
export async function loadBinary(wasm, options = {}) {
    if (Object.keys(options).some((key) => key.startsWith("polyglue"))) {
        throw new TypeError("The polyglue module settings belong to PolyGlue");
    }

    const location = new URL(wasm ?? `native/${binary}.wasm`, new URL("../../", import.meta.url));

    if (current === null) {
        const loading = open(location, options);
        current = { location: location.href, loading };
        // A failed load leaves nothing behind, so the app can show the failure and load again.
        loading.catch(() => (current = null));
    } else if (current.location !== location.href) {
        throw failure(PolyGlueStatus.InvalidState, `PolyGlue is already loaded from ${current.location}`);
    }

    return current.loading;
}

async function open(location, options) {
    const { default: factory } = await reach(loaderOf(location), (loader) => import(loader));
    let memory;
    const polyglueHost = {
        call(request) {
            const { host, key } = memory.hosted(memory.numbers.getUint32(request, true));
            return hosts.get(host).dispatch(key, request);
        },
        drop(object) {
            const { host, key } = memory.hosted(object);
            memory.free(object);
            hosts.get(host).drop(key);
        },
        create: (host, identity, implementation, details) => hosts.get(host).create(identity, implementation, details),
        signal: (host, key, ready) => hosts.get(host).signal(key, ready),
        open: (host, key, address, size) => hosts.get(host).open(key, address, size),
    };
    const module = await reach(location.href, () => factory({ ...options, polyglueHost, locateFile: (path) => (path.endsWith(".wasm") ? location.href : new URL(path, location).href) }));

    if (module._polyglue_wasm_version?.() !== version || !(module.HEAPU8 instanceof Uint8Array)) {
        throw failure(PolyGlueStatus.IncompatibleAbi, `The app binary ${location.href} was built with another version of the PolyGlue support, or without HEAPU8 in EXPORTED_RUNTIME_METHODS`);
    }

    memory = new WasmMemory(module);
    return memory;
}

// The JavaScript loader next to the binary. A location without a folder, such as a blob or data URL, has nothing next to it.
function loaderOf(location) {
    try {
        return new URL(`${binary}.mjs`, location).href;
    } catch {
        throw failure(PolyGlueStatus.MissingBinary, `PolyGlue cannot find ${binary}.mjs next to a ${location.protocol} location. Pass the location of ${binary}.wasm in the folder that also holds ${binary}.mjs`);
    }
}

async function reach(location, use) {
    try {
        return await use(location);
    } catch (error) {
        throw failure(PolyGlueStatus.MissingBinary, `PolyGlue could not load the app binary ${location}: ${failureMessage(error)}`);
    }
}

export function addHost(host) {
    hosts.set(host.address, host);
}
