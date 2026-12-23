import { PolyGlueError } from "./polyglue-error.mjs";
import { declareCreator, setService } from "./polyglue.mjs";

// Dart Web reaches the generated JavaScript module only through these calls. Each settles a failure into a plain result, so Dart never has to catch a JavaScript exception, whose shape differs between the Dart compilers.
export function dartWebHost(module) {
    const calls = Object.freeze({ call, invoke, property, callAsync, construct, bigint, text, bigints, texts, set, map, items, iterate, next, close, iterable, fail, rejection, declareCreator: declareDartCreator, setService: setDartService });
    return Object.freeze({ module, calls });
}

function call(target, method, args) {
    try {
        return { ok: true, value: target[method](...args) };
    } catch (error) {
        return failure(error);
    }
}

function invoke(target, args) {
    try {
        return { ok: true, value: target(...args) };
    } catch (error) {
        return failure(error);
    }
}

// Reads a property whose getter may fail, such as the size of a released PolyGlueData.
function property(target, name) {
    try {
        return { ok: true, value: target[name] };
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

// Sets a Dart implementation in a service slot and returns the function that clears the slot while it still holds it.
function setDartService(service, implementation) {
    try {
        return { ok: true, value: setService(service, implementation) };
    } catch (error) {
        return failure(error);
    }
}

// A Dart creator returns the text of its failure, which the bridge reports as the cause of the failed creation.
function declareDartCreator(identity, create) {
    declareCreator(identity, () => {
        const failure = create();

        if (failure !== null && failure !== undefined) {
            throw new Error(failure);
        }
    });
}

function bigint(value) {
    return BigInt(value);
}

function text(value) {
    return value.toString();
}

function bigints(values, signed) {
    return signed ? BigInt64Array.from(values, BigInt) : BigUint64Array.from(values, BigInt);
}

function texts(values) {
    return Array.from(values, (value) => value.toString());
}

function set(items) {
    return new Set(items);
}

function map(pairs) {
    const result = new Map();

    for (let index = 0; index < pairs.length; index += 2) {
        result.set(pairs[index], pairs[index + 1]);
    }

    return result;
}

// The items of a Set, or the key and value pairs of a Map, in their order.
function items(values) {
    return Array.from(values);
}

function iterate(iterable) {
    return call(iterable, Symbol.asyncIterator, []);
}

// The next step of a stream, settled into a result so a failure reaches Dart with its PolyGlue status.
async function next(iterator) {
    try {
        return { ok: true, value: await iterator.next() };
    } catch (error) {
        return failure(error);
    }
}

// Ends a stream the Dart listener cancelled, which cancels the native stream and settles a step that still waits for an item.
async function close(iterator) {
    await iterator.return();
}

// A Dart stream offered as an AsyncIterable. Each step pulls one item from Dart, and an early end cancels the Dart subscription.
function iterable(pull, stop) {
    const iterator = {
        next: async () => {
            const [more, value] = await pull();
            return more ? { done: false, value } : { done: true, value: undefined };
        },
        return: async () => {
            await stop();
            return { done: true, value: undefined };
        },
        [Symbol.asyncIterator]: () => iterator,
    };
    return iterator;
}

// The failure of a Dart implementation, which a synchronous call throws and an async operation rejects with. A Dart implementation reports its failure through it, so the JavaScript bridge sees a PolyGlueError that keeps its status and details.
function rejection(status, operation, phase, message) {
    return new PolyGlueError(status, operation === null ? null : { operation, phase, message });
}

function fail(status, operation, phase, message) {
    throw rejection(status, operation, phase, message);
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
