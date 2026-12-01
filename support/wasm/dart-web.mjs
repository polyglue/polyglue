import { PolyGlueError } from "./polyglue-error.mjs";

// Dart Web reaches the generated bindings only through these calls. Each settles a failure into a plain result, so Dart never has to catch a JavaScript exception, whose shape differs between the Dart compilers.
export function dartWebHost(module, bindings) {
    const calls = Object.freeze({ call, callAsync, construct, bigint, text, fail });
    return Object.freeze({ module, bindings, calls });
}

function call(target, method, args) {
    try {
        return { ok: true, value: target[method](...args) };
    } catch (error) {
        return failure(error);
    }
}

async function callAsync(target, method, args) {
    try {
        return { ok: true, value: await target[method](...args) };
    } catch (error) {
        return failure(error);
    }
}

function construct(module, name, args) {
    try {
        return { ok: true, value: new module[name](...args) };
    } catch (error) {
        return failure(error);
    }
}

function bigint(value) {
    return BigInt(value);
}

function text(value) {
    return value.toString();
}

// A Dart implementation reports its failure through this call, so the JavaScript bridge sees a PolyGlueError that keeps its status and details.
function fail(status, operation, phase, message) {
    throw new PolyGlueError(status, operation === null ? null : { operation, phase, message });
}

// The bridge rejects a value of the wrong shape with a TypeError or RangeError before it reaches the core, which Dart sees as an invalid argument.
function failure(error) {
    if (error instanceof PolyGlueError) {
        return { ok: false, status: error.status, details: error.details };
    }

    if (error instanceof TypeError || error instanceof RangeError) {
        return { ok: false, status: "invalidArgument", details: { operation: "", phase: "call", message: error.message } };
    }

    throw error;
}
