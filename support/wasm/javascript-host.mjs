import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { WasmHost } from "./wasm-host.mjs";
import { addHost, loadBinary } from "./wasm-loader.mjs";

const javascript = 6;

// The objects and functions that native code holds, by the key it knows them by, with the type that calls them.
const objects = new Map();

// How JavaScript creates the class the IDL names for a service, by the name of the service. A generated module adds its own when the app imports it.
const creators = new Map();

let host = null;
let nextKey = 1;

const handlers = {
    call(key, method, block, submit, completion) {
        const { type, target } = objects.get(key);
        type.dispatch(target, method, block, submit, completion);
    },
    drop: (key) => objects.delete(key),
    create(service, implementation) {
        const creator = creators.get(service);

        if (creator === undefined) {
            const dot = service.lastIndexOf(".");
            const message = `${service.slice(dot + 1)} is implemented in JavaScript by ${implementation}, and the app has not imported the generated module of ${service.slice(0, dot)} yet. Import it before native code calls this service, or set the service in its slot`;
            throw new PolyGlueError(PolyGlueStatus.NotReady, { operation: "", phase: "create", message });
        }

        creator();
    },
};

export async function openHost(wasm, options) {
    const memory = await loadBinary(wasm, options);

    if (host === null) {
        const opened = new WasmHost(memory, javascript, handlers);
        addHost(opened);
        host = opened;
    }
}

export function closeHost() {
    host?.close();
}

// The host that the calls of JavaScript go through. A call before the load names what the app used too early.
export function currentHost(user = "it") {
    if (host === null) {
        throw new PolyGlueError(PolyGlueStatus.NotReady, { operation: "", phase: "call", message: `PolyGlue is not loaded. Call await PolyGlue.load() before using ${user}` });
    }

    return host;
}

export function addCreator(service, create) {
    creators.set(service, create);
}

// The object of JavaScript that native code knows by a key.
export function objectOf(key) {
    return objects.get(key).target;
}

// Makes an owner of a JavaScript object, which native code calls through its type.
export function implement(type, target) {
    const key = nextKey;
    nextKey += 1;
    objects.set(key, { type, target });

    try {
        return currentHost().implement(`${type.prefix}_wire_implement`, key);
    } catch (error) {
        objects.delete(key);
        throw error;
    }
}
