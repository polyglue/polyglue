import { providerFailure } from "./failure.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { codeOf, statusOf } from "./polyglue-status.mjs";
import { WasmHost } from "./wasm-host.mjs";
import { addHost, loadBinary } from "./wasm-loader.mjs";

const dart = 5;

// Dart gets a failure as a plain object, because the shape of a caught JavaScript error differs between its compilers.
function settle(run) {
    try {
        return { ok: true, value: run() ?? null };
    } catch (error) {
        // A failure of the runtime keeps its status, such as a close that is pending.
        if (error instanceof PolyGlueError) {
            return { ok: false, status: codeOf(error.status), ...error.details };
        }

        const { status, details } = providerFailure(error);
        return { ok: false, status: codeOf(status), ...details };
    }
}

// Throws the failure that a function of Dart answered with, and returns its value otherwise.
function unwrap({ ok, value, status, operation, phase, message }) {
    if (!ok) {
        throw new PolyGlueError(statusOf(status), { operation, phase, message });
    }

    return value;
}

// The functions of the host that Dart calls, which never throw.
const functions = [
    "allocateData",
    "borrowData",
    "call",
    "cancel",
    "cancelStream",
    "checkContract",
    "clearService",
    "close",
    "containsService",
    "copyData",
    "createStream",
    "dataCopyCount",
    "dataSize",
    "endStream",
    "getService",
    "hold",
    "identify",
    "implement",
    "keyOf",
    "lendData",
    "offer",
    "readData",
    "release",
    "request",
    "retain",
    "revokeData",
    "setService",
    "sliceData",
    "start",
    "subscribe",
    "supports",
    "take",
    "upgrade",
    "watch",
    "weaken",
    "writeData",
];

// Loads the app binary, which Dart shares with the JavaScript of the page, and opens a host for one program of Dart. The handlers answer with the same plain objects.
export async function openDartHost(handlers, wasm = undefined, options = undefined) {
    let memory;

    try {
        memory = await loadBinary(wasm, options);
    } catch (error) {
        return settle(() => {
            throw error;
        });
    }

    return settle(() => {
        const host = new WasmHost(memory, dart, {
            call: (key, method, block, submit, completion) => unwrap(handlers.call(key, method, block, submit === null ? null : (bytes) => settle(() => submit(bytes)), completion === null ? null : settledCompletion(host, completion))),
            drop: (key) => handlers.drop(key),
            create: (service, implementation) => unwrap(handlers.create(service, implementation)),
        });
        addHost(host);
        const settled = Object.fromEntries(functions.map((name) => [name, (...values) => settle(() => host[name](...values))]));
        return Object.freeze({
            ...settled,
            // An item is null at the end of the stream, and pending tells that none is there yet.
            next: (subscription) =>
                settle(() => {
                    const item = host.next(subscription);
                    return { pending: item === undefined, item: item ?? null };
                }),
            failStream: (producer, status, operation, phase, message) => settle(() => host.failStream(producer, new PolyGlueError(statusOf(status), { operation, phase, message }))),
        });
    });
}

function settledCompletion(host, completion) {
    return Object.freeze({
        complete: (bytes) => settle(() => completion.complete(bytes)),
        fail: (status, message) => settle(() => completion.fail(new PolyGlueError(statusOf(status), { operation: "", phase: "provider", message }))),
        cancelled: () => settle(() => completion.cancelled()),
        onCancel: (stop) => settle(() => host.watch("cancellation", completion, stop)),
        end: () => settle(() => completion.end()),
    });
}
