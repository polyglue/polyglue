import { failureMessage } from "./failure-message.mjs";
import { binary } from "./polyglue-binary.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { WasmBridge, abiVersion } from "./wasm-bridge.mjs";

// Every module of an app reaches one WebAssembly instance. The record lives on the global object, so the support copy of each module finds the same instance.
const runtimeKey = globalThis.Symbol.for("polyglue.runtime");
const serviceKey = globalThis.Symbol.for("polyglue.service");

// The owner behind every proxy of every module, so a proxy that one module returns lends its own reference when another module passes it, and a cast of any module finds it.
const proxyOwnersKey = globalThis.Symbol.for("polyglue.proxy-owners");
globalThis[proxyOwnersKey] ??= new globalThis.WeakMap();
export const proxyOwners = globalThis[proxyOwnersKey];

// The derived interfaces JavaScript implements, by the identity of every base they inherit, deepest first. Each generated module declares its own when the app imports it, even under a base another module declares, so a JavaScript object passed or stored as a base binds as the most derived interface it implements.
const descendantsKey = globalThis.Symbol.for("polyglue.descendants");
globalThis[descendantsKey] ??= new globalThis.Map();

export function declareDescendant(baseIdentity, descendant) {
    const known = globalThis[descendantsKey].get(baseIdentity) ?? [];
    globalThis[descendantsKey].set(baseIdentity, [...known, descendant].sort((left, right) => right.depth - left.depth));
}

// The most derived interface of a base that a JavaScript object implements, or undefined when it implements none.
export function descendantOf(baseIdentity, value) {
    return globalThis[descendantsKey].get(baseIdentity)?.find((descendant) => descendant.accepts(value));
}

// The creators of the implementations the IDL names, by service identity. The generated module of each interface declares its creators when the app imports it, and the global record lets the support copy of each module reach the same creators.
const creatorsKey = globalThis.Symbol.for("polyglue.creators");
globalThis[creatorsKey] ??= new globalThis.Map();

function failure(status, message) {
    return new PolyGlueError(status, { operation: "", phase: "load", message });
}

// Loads the app binary once when the app starts. A relative location resolves against the folder of the generated JavaScript, and the default is the binary next to it. The options are Emscripten module settings such as print, and the polyglue settings belong to the bridge.
function load(wasm, options = {}) {
    try {
        return begin(wasm, options);
    } catch (error) {
        return globalThis.Promise.reject(error);
    }
}

// Loading the same binary again returns the promise of the first load, so every caller waits for one instance.
function begin(wasm, options) {
    if (globalThis.Object.keys(options).some((key) => key.startsWith("polyglue"))) {
        throw new globalThis.TypeError("The polyglue module settings belong to the PolyGlue bridge");
    }

    const location = new globalThis.URL(wasm ?? `../../${binary}.wasm`, import.meta.url);
    const current = globalThis[runtimeKey];

    if (current !== undefined) {
        if (current.abi !== abiVersion) {
            throw failure(PolyGlueStatus.IncompatibleAbi, `PolyGlue was loaded by support code of another version, so module code generated for ABI ${abiVersion} cannot use it`);
        }

        if (current.location !== location.href) {
            throw failure(PolyGlueStatus.InvalidState, `PolyGlue is already loaded from ${current.location}`);
        }

        return current.loading;
    }

    const loader = loaderOf(location);
    const record = { abi: abiVersion, location: location.href, bridge: null, loading: null };
    record.loading = open(location, loader, options, record);
    globalThis[runtimeKey] = record;
    return record.loading;
}

// The Emscripten loader next to the binary. A location without a folder, such as a blob or data URL, has nothing next to it.
function loaderOf(location) {
    try {
        return new globalThis.URL(`${binary}.mjs`, location);
    } catch {
        throw failure(PolyGlueStatus.MissingBinary, `PolyGlue cannot find ${binary}.mjs next to a ${location.protocol} location. Pass the location of ${binary}.wasm in the folder that also holds ${binary}.mjs`);
    }
}

// A failed load leaves nothing behind, so the app can show the failure and call load again.
async function open(location, loader, options, record) {
    let factory;

    try {
        ({ default: factory } = await import(loader.href));
    } catch (error) {
        delete globalThis[runtimeKey];
        throw failure(PolyGlueStatus.MissingBinary, `PolyGlue could not load the app binary ${loader.href}: ${failureMessage(error)}`);
    }

    try {
        record.bridge = await WasmBridge.load(factory, { ...options, locateFile: (path) => (path.endsWith(".wasm") ? location.href : new globalThis.URL(path, location).href) });
    } catch (error) {
        delete globalThis[runtimeKey];

        if (error instanceof PolyGlueError) {
            throw error;
        }

        throw failure(PolyGlueStatus.MissingBinary, `PolyGlue could not load the app binary ${location.href}: ${failureMessage(error)}`);
    }
}

// Closing before the app binary is loaded finds nothing to close.
function close() {
    globalThis[runtimeKey]?.bridge?.close();
}

/** The app binary of the page or process. Await load once when the app starts, before any other PolyGlue call. close detaches JavaScript and leaves the other languages working: it clears the services JavaScript set, ends its observations and every reference it holds, and the next use attaches JavaScript again. */
export const PolyGlue = globalThis.Object.freeze({ load, close });

// The instance a module calls through. A call before load finishes names the module whose call came too early.
export function polyglueRuntime(module) {
    const record = globalThis[runtimeKey];

    if (record === undefined || record.bridge === null) {
        throw new PolyGlueError(PolyGlueStatus.NotReady, { operation: "", phase: "call", message: `PolyGlue is not loaded. Call await PolyGlue.load() before using module ${module}` });
    }

    if (record.abi !== abiVersion) {
        throw new PolyGlueError(PolyGlueStatus.IncompatibleAbi, { operation: "", phase: "call", message: `Module ${module} was generated for ABI ${abiVersion}, and PolyGlue was loaded for ABI ${record.abi}` });
    }

    return record.bridge;
}

// Declares how JavaScript creates the implementation of a service the first time native code calls it through the empty slot. A module that is imported again declares the same creator again.
export function declareCreator(identity, create) {
    globalThis[creatorsKey].set(identity, create);
}

// The class an implementations module exports under the name the IDL gives. A missing export fails the creation with a message that names it.
export function implementationClass(implementations, specifier, name, identity) {
    const found = implementations[name];

    if (typeof found !== "function") {
        throw new PolyGlueError(PolyGlueStatus.MissingService, { operation: "", phase: "create", message: `${specifier} does not export the class ${name} that the IDL names for ${identity}. Export it from that module` });
    }

    return found;
}

function entry(type) {
    const found = type?.[serviceKey];

    if (found === undefined) {
        throw new globalThis.TypeError("Expected the service type of a PolyGlue interface");
    }

    return found;
}

function implementation(type) {
    const found = entry(type);

    if (found.dispatch === null) {
        throw new globalThis.TypeError(`${found.name} is implemented in another language, so JavaScript cannot set it`);
    }

    return found;
}

// Stores an implementation in its service slot and returns the key of its provider, or zero for a proxy, whose provider belongs to another language.
function storeService(found, provider) {
    const bridge = found.bridge();
    const owner = proxyOwners.get(provider);

    // A proxy is stored as the reference it already holds, so the slot reaches its provider directly.
    if (owner !== undefined) {
        bridge.putService(`_polyglue_wasm_service_put_${found.suffix}`, owner.retained);
        return 0;
    }

    // A JavaScript object of a derived interface, of any module, is stored as that interface, so a caller of the slot can cast it down.
    const descendant = descendantOf(found.identity, provider);

    if (descendant === undefined) {
        return bridge.setService(`_polyglue_wasm_service_set_${found.suffix}`, found.dispatch(bridge, provider));
    }

    const lent = descendant.lend(bridge, provider);

    try {
        bridge.putService(`_polyglue_wasm_service_put_${found.suffix}`, lent);
        return bridge.providerKey(lent);
    } finally {
        lent.release();
    }
}

// Sets an implementation in a service slot and returns the function that clears the slot while it still holds that implementation. It never clears a reference to an implementation of another language.
export function setService(type, provider) {
    const found = implementation(type);
    const key = storeService(found, provider);
    return key === 0 ? () => {} : found.bridge().ownServiceClear(`_polyglue_wasm_service_holder_${found.suffix}`, `_polyglue_wasm_service_clear_${found.suffix}`, key);
}

/** Every interface has one service slot in the process runtime. A layer that implements the interface can set it, the last implementation set wins and every caller reaches it. */
export const ServiceRegistry = globalThis.Object.freeze({
    set(type, provider) {
        storeService(implementation(type), provider);
    },
    get(type) {
        const found = entry(type);
        const bridge = found.bridge();
        return found.proxy(bridge, bridge.getService(`_polyglue_wasm_service_get_${found.suffix}`));
    },
    clear(type) {
        const found = entry(type);
        found.bridge().changeService(`_polyglue_wasm_service_clear_${found.suffix}`);
    },
    contains(type) {
        const found = entry(type);
        return found.bridge().containsService(`_polyglue_wasm_service_contains_${found.suffix}`);
    },
    notify(type) {
        const found = entry(type);
        found.bridge().changeService(`_polyglue_wasm_service_notify_${found.suffix}`);
    },
    observe(type, listener) {
        const found = entry(type);
        return found.bridge().observeService(`_polyglue_wasm_service_observe_${found.suffix}`, listener);
    },
});
