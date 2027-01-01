import { providerFailure } from "./failure.mjs";
import { currentHost } from "./javascript-host.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { Reader } from "./reader.mjs";
import { typeOf } from "./type-registry.mjs";
import { Writer } from "./writer.mjs";

// What a call needs to know: the exported function, the types of its parameters and of its result, and whether it is async.
export function describe(name, parameters, result, asynchronous) {
    return Object.freeze({ name, parameters: parameters.map(typeOf), result: result === null ? null : typeOf(result), asynchronous });
}

// A method by the C name of its function.
export function method(name, parameters = [], result = null) {
    return describe(`${name}_wire`, parameters, result, false);
}

export function asyncMethod(name, parameters = [], result = null) {
    return describe(`${name}_wire`, parameters, result, true);
}

// Reads a block that a call returned, and then gives its memory back.
export function receive({ bytes, owner }, type) {
    try {
        return Reader.read(bytes, (reader) => type.read(reader));
    } finally {
        if (owner !== null) {
            currentHost().release("value", owner);
        }
    }
}

// Calls a function of a module. A method of an object gives its reference, and an async one returns a promise and takes its options after its arguments.
export function call(module, description, reference, values) {
    return description.asynchronous ? callAsync(module, description, reference, values) : callNow(module, description, reference, values);
}

function writeArguments(writer, description, values) {
    description.parameters.forEach((type, index) => type.write(writer, values[index]));
}

function callNow(module, description, reference, values) {
    const host = module.host();
    const block = Writer.write((writer) => writeArguments(writer, description, values), (bytes) => host.call(description.name, reference?.token ?? null, bytes));
    return description.result === null ? undefined : receive(block, description.result);
}

// The signal of the options cancels the operation, as it cancels a fetch. A signal that already aborted keeps the operation from starting.
async function callAsync(module, description, reference, values) {
    const host = module.host();
    const signal = values[description.parameters.length]?.signal ?? null;

    // Any AbortSignal cancels a call, also one of another window, which is no instance of the class here.
    if (signal !== null && (typeof signal.throwIfAborted !== "function" || typeof signal.addEventListener !== "function")) {
        throw new TypeError("The signal of an async call must be an AbortSignal");
    }

    signal?.throwIfAborted();
    const operation = Writer.write((writer) => writeArguments(writer, description, values), (bytes) => host.start(description.name, reference?.token ?? null, bytes));

    try {
        await finished(host, operation, signal);
        const block = host.take(operation, description.result !== null);
        return block === null ? undefined : receive(block, description.result);
    } catch (error) {
        throw signal?.aborted && error instanceof PolyGlueError && error.status === PolyGlueStatus.Cancelled ? signal.reason : error;
    } finally {
        host.release("operation", operation);
    }
}

async function finished(host, operation, signal) {
    const cancel = () => host.cancel(operation);
    signal?.addEventListener("abort", cancel, { once: true });

    // Native code can run JavaScript while it starts the operation, so the signal may have aborted before it was listened to.
    if (signal?.aborted) {
        cancel();
    }

    try {
        await new Promise((resolve) => host.watch("operation", operation, resolve));
    } finally {
        signal?.removeEventListener("abort", cancel);
    }
}

// Runs a method of a JavaScript object that native code called.
export function answer(description, run, block, submit, completion) {
    const ends = [];

    try {
        const values = Reader.read(block, (reader) => description.parameters.map((type) => type.read(reader)), ends);

        if (description.asynchronous) {
            void settle(description, completion, run(values));
            return;
        }

        const value = run(values);

        if (description.result !== null) {
            Writer.write((writer) => description.result.write(writer, value), submit);
        } else if (typeof value?.then === "function") {
            throw new TypeError("A synchronous method must not return a promise");
        }
    } finally {
        // The bytes a caller lent are out of reach once its call returns.
        ends.forEach((end) => end());
    }
}

// Finishes an async call with what the promise of the implementation gives.
async function settle(description, completion, promise) {
    try {
        const value = await promise;

        if (description.result === null) {
            completion.complete(null);
        } else {
            Writer.write((writer) => description.result.write(writer, value), (bytes) => completion.complete(bytes));
        }
    } catch (error) {
        fail(completion, providerFailure(error));
    } finally {
        completion.end();
    }
}

function fail(completion, failure) {
    try {
        completion.fail(failure);
    } catch {
        // The caller cancelled the call, so nobody waits for its outcome.
    }
}
