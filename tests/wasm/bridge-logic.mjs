import { dirname, resolve } from "node:path";
import { pathToFileURL } from "node:url";

// Drives the JavaScript bridge against a small fake module, so streams, cancellation and provider failures are checked without a compiled WebAssembly instance.
const [generatedPath] = process.argv.slice(2);
const support = resolve(dirname(resolve(generatedPath)), "support/wasm");
const { WasmBridge } = await import(pathToFileURL(resolve(support, "wasm-bridge.mjs")));
const { PolyGlueError } = await import(pathToFileURL(resolve(support, "polyglue-error.mjs")));
const { PolyGlueStatus, codeOf } = await import(pathToFileURL(resolve(support, "polyglue-status.mjs")));
const { adaptExternal } = await import(pathToFileURL(resolve(support, "external-conversion.mjs")));
const { PolyGlue, declareCreator, implementationClass } = await import(pathToFileURL(resolve(support, "polyglue.mjs")));

function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

async function failure(action) {
    try {
        await action();
    } catch (error) {
        return error;
    }

    return null;
}

function turn() {
    return new Promise((resolve) => setTimeout(resolve, 0));
}

const heap = new Uint8Array(1 << 18);
const view = () => new DataView(heap.buffer);
const readWord = (address) => view().getBigUint64(address, true);
const writeWord = (address, value) => view().setBigUint64(address, value, true);
const ticketAt = (address) => readWord(address + 24);
const notReady = codeOf(PolyGlueStatus.NotReady);
const cancelledCode = codeOf(PolyGlueStatus.Cancelled);
let host;
let top = 64;
let nextTicket = 100n;
let nextOwner = 500n;
let memoryLeft = Infinity;
let implementationKey = 0;
let clearedSlots = 0;
let slotHolder = 4096;
let holdStatus = 0;

// A fake stream keeps a queue, demand, a terminal state and one-shot watches, like the native stream runtime.
const streams = new Map();
const signal = (stream, side) => {
    const key = stream[side];

    if (key !== null) {
        stream[side] = null;
        host.polyglueSignal(key);
    }
};
const consumerReady = (stream) => stream.cancelled || stream.queue.length > 0 || (stream.ended !== null && !stream.delivered);
const producerReady = (stream) => stream.cancelled || (stream.subscribed && stream.demand > 0 && stream.queue.length < 16);
const cancelRequests = [];
const cancelReleases = [];
const cancelObservers = new Map();
const finished = [];
const finishedMessages = [];
const providerReleases = [];
const reports = [];
const destroyedDetails = [];
const detailsPart = (details, part) => (part === 0 ? "" : part === 1 ? reports[details - 1].phase : reports[details - 1].message);

const module = {
    HEAPU8: heap,
    _malloc: (size) => {
        if (memoryLeft === 0) {
            return 0;
        }

        memoryLeft -= 1;
        const address = top;
        top += Math.ceil(size / 8) * 8 + 8;
        return address;
    },
    _free: () => {},
    _polyglue_wasm_abi: () => 6,
    _polyglue_wasm_hold: () => holdStatus,
    _polyglue_wasm_bind_creators: () => 0,
    _check: () => 0,
    _polyglue_wasm_values_create: () => 0,
    _polyglue_wasm_execution_cancelled: (execution, output) => {
        heap[output] = 0;
        return 0;
    },
    _finish: (tokens, status, result, values, details) => {
        finished.push(status);
        finishedMessages.push(details === 0 ? "" : reports[details - 1].message);
    },
    _lend: (key, output) => {
        nextOwner += 1n;
        writeWord(output + 24, nextOwner);
        return 0;
    },
    _set: (key) => {
        implementationKey = key;
        return 0;
    },
    _holder: () => slotHolder,
    _clear: () => {
        clearedSlots += 1;
        return 0;
    },
    // A call whose result holds the owners 21 and 22, with an external type between them.
    _pair: (input, result) => {
        writeWord(result + 24, 21n);
        writeWord(result + 40 + 24, 22n);
        return 0;
    },
    _polyglue_wasm_stream_create: (capacity, producerOutput, sourceOutput) => {
        const stream = { queue: [], demand: 0, subscribed: false, cancelled: false, ended: null, delivered: false, consumerWatch: null, producerWatch: null, departureWatch: null, source: nextTicket + 1n };
        streams.set(nextTicket, stream);
        streams.set(nextTicket + 1n, stream);
        writeWord(producerOutput + 24, nextTicket);
        writeWord(sourceOutput + 24, nextTicket + 1n);
        nextTicket += 2n;
        return 0;
    },
    _polyglue_wasm_stream_subscribe: (source, output) => {
        const stream = streams.get(ticketAt(source));

        if (stream.subscribed || stream.cancelled) {
            return codeOf(PolyGlueStatus.InvalidState);
        }

        stream.subscribed = true;
        streams.set(nextTicket, stream);
        writeWord(output + 24, nextTicket);
        nextTicket += 1n;
        signal(stream, "producerWatch");
        return 0;
    },
    _polyglue_wasm_stream_request: (low, high, context, ticket, count) => {
        const stream = streams.get(ticket);
        stream.demand += count;

        if (producerReady(stream)) {
            signal(stream, "producerWatch");
        }

        return 0;
    },
    _polyglue_wasm_stream_cancel: (low, high, context, ticket) => {
        const stream = streams.get(ticket);
        stream.cancelled = true;
        stream.queue = [];
        stream.consumerWatch = null;
        signal(stream, "departureWatch");
        signal(stream, "producerWatch");
        return 0;
    },
    _polyglue_wasm_stream_release: () => 0,
    _polyglue_wasm_stream_end: (low, high, context, ticket, status) => {
        const stream = streams.get(ticket);

        if (stream.cancelled) {
            return cancelledCode;
        }

        stream.ended = status;
        signal(stream, "consumerWatch");
        return 0;
    },
    // The fake details are the 1-based index of a report, which the failed end hands to the reader.
    _polyglue_wasm_stream_fail: (low, high, context, ticket, status, details) => {
        const stream = streams.get(ticket);

        if (stream.cancelled) {
            return cancelledCode;
        }

        stream.ended = status;
        stream.details = details;
        signal(stream, "consumerWatch");
        return 0;
    },
    _polyglue_wasm_stream_watch: (ticket, key, kind) => {
        const stream = streams.get(ticketAt(ticket));
        const side = ["consumerWatch", "producerWatch", "departureWatch"][kind];
        stream[side] = key;

        if ([consumerReady, producerReady, () => stream.cancelled][kind](stream)) {
            signal(stream, side);
        }

        return 0;
    },
    _take: (subscription, header, result) => {
        const stream = streams.get(ticketAt(subscription));

        if (stream.cancelled) {
            return cancelledCode;
        }

        if (stream.queue.length > 0) {
            view().setUint32(header, 1, true);
            writeWord(result, stream.queue.shift());
            signal(stream, "producerWatch");
            return 0;
        }

        if (stream.ended !== null && !stream.delivered) {
            stream.delivered = true;
            view().setUint32(header, 2, true);
            view().setUint32(header + 4, stream.ended, true);
            view().setUint32(header + 8, stream.details ?? 0, true);
            return 0;
        }

        return notReady;
    },
    _offer: (producer, item) => {
        const stream = streams.get(ticketAt(producer));

        if (stream.cancelled) {
            return cancelledCode;
        }

        if (!producerReady(stream)) {
            return notReady;
        }

        stream.queue.push(readWord(item));
        stream.demand -= 1;
        signal(stream, "consumerWatch");
        return 0;
    },
    _polyglue_wasm_cancel_source_create: (sourceOutput, tokenOutput) => {
        writeWord(sourceOutput + 24, nextTicket);
        writeWord(tokenOutput + 24, nextTicket + 1000n);
        nextTicket += 1n;
        return 0;
    },
    _polyglue_wasm_cancel_source_request: (low, high, context, ticket) => {
        cancelRequests.push(ticket);
        return 0;
    },
    _polyglue_wasm_cancel_source_release: (low, high, context, ticket) => {
        cancelReleases.push(ticket);
        return 0;
    },
    _polyglue_wasm_cancel_token_release: () => 0,
    _polyglue_wasm_cancel_requested: (token, output) => {
        heap[output] = ticketAt(token) === 7n ? 1 : 0;
        return 0;
    },
    _polyglue_wasm_cancel_observe: (key, token, output) => {
        cancelObservers.set(ticketAt(token), key);
        writeWord(output + 24, 9000n);
        return 0;
    },
    _polyglue_wasm_cancel_observer_release: () => 0,
    _polyglue_wasm_provider_release: (low, high, context, ticket) => {
        providerReleases.push(ticket);
        return 0;
    },
    _polyglue_wasm_error_details_report: (details, status, phase, phaseSize, message, messageSize) => {
        const text = new TextDecoder();
        reports.push({ status, phase: text.decode(heap.subarray(phase, phase + phaseSize)), message: text.decode(heap.subarray(message, message + messageSize)) });
        view().setUint32(details, reports.length, true);
    },
    _polyglue_wasm_error_details_size: (details, part) => new TextEncoder().encode(detailsPart(details, part)).length,
    _polyglue_wasm_error_details_data: (details, part) => {
        const bytes = new TextEncoder().encode(detailsPart(details, part));
        const address = module._malloc(bytes.length);
        heap.set(bytes, address);
        return address;
    },
    _polyglue_wasm_error_details_destroy: (details) => destroyedDetails.push(details),
};

const bridge = await WasmBridge.load(
    (options) => {
        host = options;
        return Promise.resolve(module);
    },
    {},
);
const decode = (output) => output[0];
const encode = (value, words) => {
    words[0] = BigInt(value);
};

// A JavaScript producer starts no upstream work before a subscriber asks, and its items arrive in order through the bounded window.
let pulled = 0;
async function* numbers() {
    for (let value = 1; value <= 40; value += 1) {
        pulled += 1;
        yield value;
    }
}

const stream = bridge.stream(bridge.produce(numbers(), "_offer", 1, false, encode), "_take", 1, false, decode);
await turn();
check(pulled === 0, "A producer starts no upstream work before a subscriber asks");
const seen = [];

for await (const value of stream) {
    seen.push(value);
}

check(seen.length === 40 && seen.every((value, index) => value === BigInt(index + 1)), "Every item arrives in order");
const second = await failure(() => stream[Symbol.asyncIterator]());
check(second instanceof PolyGlueError && second.status === PolyGlueStatus.InvalidState, "A stream admits one subscription");

// Leaving the loop early cancels the subscription and returns the producer's iterator.
let returned = false;
async function* endless() {
    try {
        for (let value = 0; ; value += 1) {
            yield value;
        }
    } finally {
        returned = true;
    }
}

for await (const value of bridge.stream(bridge.produce(endless(), "_offer", 1, false, encode), "_take", 1, false, decode)) {
    if (value === 3n) {
        break;
    }
}

for (let attempt = 0; attempt < 20 && !returned; attempt += 1) {
    await turn();
}

check(returned, "A cancelled subscription returns the producer's iterator");

// Ending a reader settles every step that still waits for an item, although native code drops the watch of a cancelled reader.
const idle = { [Symbol.asyncIterator]: () => ({ next: () => new Promise(() => {}) }) };
const waiting = bridge.stream(bridge.produce(idle, "_offer", 1, false, encode), "_take", 1, false, decode)[Symbol.asyncIterator]();
const steps = [waiting.next(), waiting.next()];
await turn();
await waiting.return();
const settled = await Promise.race([Promise.all(steps), turn().then(turn)]);
check(settled?.every((step) => step.done), "A reader that ends settles the steps that still wait");
check((await waiting.next()).done, "A step after the end is done");

// A source hears that its reader left before it is asked, between two items and while it still waits for one.
const source = (next) => {
    const calls = { next: 0, return: 0 };
    const iterator = { next: () => next(++calls.next), return: async () => (calls.return += 1) };
    return { calls, iterable: { [Symbol.asyncIterator]: () => iterator } };
};
const one = (count) => (count === 1 ? Promise.resolve({ done: false, value: 1n }) : new Promise(() => {}));
const unasked = source(one);
const early = bridge.stream(bridge.produce(unasked.iterable, "_offer", 1, false, encode), "_take", 1, false, decode)[Symbol.asyncIterator]();
await early.return();
await turn();
check(unasked.calls.next === 0 && unasked.calls.return === 1, "A source nobody asked is returned without starting its work");
const pending = source(one);
const reading = bridge.stream(bridge.produce(pending.iterable, "_offer", 1, false, encode), "_take", 1, false, decode)[Symbol.asyncIterator]();
check((await reading.next()).value === 1n, "A source delivers its first item");
await turn();
check(pending.calls.next === 2 && pending.calls.return === 0, "A source is asked for the next item ahead of its reader");
await reading.return();
await turn();
check(pending.calls.return === 1, "A source that still waits for its next item is returned when its reader leaves");

// A failing producer, and an item its encoder rejects, both end the stream as a provider failure.
async function* failing() {
    yield 1;
    throw new Error("broken");
}

async function* wrong() {
    yield "text";
}

const rejected = () => {
    throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
};
const broken = await failure(async () => {
    for await (const value of bridge.stream(bridge.produce(failing(), "_offer", 1, false, encode), "_take", 1, false, decode)) {
        check(value === 1n, "The item before the failure arrives");
    }
});
check(broken instanceof PolyGlueError && broken.status === PolyGlueStatus.ProviderFailed && broken.details?.message === "broken" && broken.details?.phase === "provider", "A producer failure reaches the consumer with its message");
check(destroyedDetails.length === 1, "The consumer releases the details of a failed end");
const mistyped = await failure(async () => {
    for await (const value of bridge.stream(bridge.produce(wrong(), "_offer", 1, false, rejected), "_take", 1, false, decode)) {
        check(value === null, "No item of the wrong type arrives");
    }
});
check(mistyped instanceof PolyGlueError && mistyped.status === PolyGlueStatus.ProviderFailed, "An item of the wrong type fails the producer");

// A JavaScript implementation that resolves with a value its encoder rejects fails as a provider, not as an invalid descriptor.
bridge.serve(new BigUint64Array([0n, 0n, 0n, 1n, 0n, 0n, 0n, 2n]), "_finish", 1, false, async () => 7, (value, words, values) => rejected(value, words, values));
await turn();
check(finished[0] === codeOf(PolyGlueStatus.ProviderFailed), "A result of the wrong type fails the implementation");

// App code may throw a value nothing can be read from. The failure still reaches the caller, synchronously and through a promise.
const unreadable = Object.create(null, { message: { get: () => { throw new Error("unreadable"); } }, name: { get: () => { throw new Error("unreadable"); } } });
const callImplementation = (implementation, width = 0) => {
    bridge.setService("_set", implementation);
    return host.polyglueDispatch(implementationKey, 0, 0, 0, 0, 4096, width, 0, 8);
};
const unread = callImplementation(() => {
    throw unreadable;
});
check(unread === codeOf(PolyGlueStatus.ProviderFailed) && reports.at(-1).message === "The thrown value has no readable message", "A thrown value without a readable message fails the call");
const tokens = new BigUint64Array([0n, 0n, 0n, 1n, 0n, 0n, 0n, 2n]);
bridge.serve(tokens, "_finish", 1, false, () => Promise.reject(unreadable), encode);
await turn();
check(finished.length === 2 && finished[1] === codeOf(PolyGlueStatus.ProviderFailed), "A rejection without a readable message fails the operation");

// Arguments are decoded inside the operation, so one its adapter rejects releases what the earlier ones hold and reports its message.
const held = [];
let heldReleases = 0;
const rejectingStart = () => {
    held.push({ release: () => (heldReleases += 1) });
    throw new PolyGlueError(PolyGlueStatus.ConversionFailed, { operation: "", phase: "conversion", message: "negative meters" });
};
bridge.serve(tokens, "_finish", 1, false, rejectingStart, encode, held);
await turn();
check(finished[2] === codeOf(PolyGlueStatus.ConversionFailed) && finishedMessages[2] === "negative meters" && heldReleases === 1, "An argument that cannot be decoded fails the operation and releases the others");

// An operation that cannot allocate its result still settles, because failing needs no memory.
bridge.serve(tokens, "_finish", 1, false, async () => {
    memoryLeft = 0;
    return 7;
}, encode);
await turn();
memoryLeft = Infinity;
check(finished.length === 4 && finished[3] === codeOf(PolyGlueStatus.ResourceExhausted), "An operation without memory for its result fails instead of staying pending");

// Native code takes over the owners of a result only when the whole result is written.
const provider = () => new BigUint64Array();
const transferTwo = (fails) => () => {
    const first = bridge.transfer(bridge.lend("_lend", provider));
    bridge.transfer(bridge.lend("_lend", provider));

    if (fails) {
        throw new TypeError("Provider must implement id");
    }

    return first;
};
check(callImplementation(transferTwo(true), 4) === codeOf(PolyGlueStatus.ProviderFailed) && providerReleases.splice(0).join(",") === "501,502", "A result that cannot be written releases the owners it prepared");
bridge.serve(tokens, "_finish", 4, false, async () => 7, transferTwo(true));
await turn();
check(finished[4] === codeOf(PolyGlueStatus.ProviderFailed) && providerReleases.splice(0).join(",") === "503,504", "An async result that cannot be written releases the owners it prepared");
check(callImplementation(transferTwo(false), 4) === 0 && readWord(4096 + 24) === 505n && providerReleases.length === 0, "A written result hands its owners to native code");
const unsent = bridge.lend("_lend", provider);
check((await failure(() => bridge.transfer(unsent)))?.status === PolyGlueStatus.InvalidState, "Only a result hands owners over");
unsent.release();
check(providerReleases.splice(0).join(",") === "507", "An owner that no result took over stays with JavaScript");

// A value from native code owns every reference in it before an adapter runs, so an adapter that fails leaves none behind.
const adopted = [];
const readPair = (convert) => (output) => [bridge.adopt(output.subarray(0, 4)), adaptExternal(output[4], convert), bridge.adopt(output.subarray(5, 9))];
const conversion = await failure(() => bridge.callStatic("_pair", 0, 9, false, false, () => {}, readPair(() => {
    throw new RangeError("negative meters");
})));
check(conversion?.status === PolyGlueStatus.ConversionFailed && conversion.details.message === "negative meters" && providerReleases.splice(0).join(",") === "21,22", "An adapter that fails releases the owners around it");
adopted.push(bridge.callStatic("_pair", 0, 9, false, false, () => {}, readPair((value) => {
    // An adapter may call native code itself, which adopts its own owners.
    adopted.push(bridge.callStatic("_pair", 0, 9, false, false, () => {}, readPair((inner) => Number(inner))));
    return Number(value) + 1;
})));
check(adopted[1][1] === 1 && bridge.words(adopted[1][0])[3] === 21n && bridge.words(adopted[1][2])[3] === 22n && bridge.words(adopted[0][2])[3] === 22n && providerReleases.length === 0, "Each owner is adopted once and in its place");

for (const [first, , last] of adopted) {
    first.release();
    last.release();
}

check(providerReleases.splice(0).join(",") === "21,22,21,22", "Each adopted owner is released once");

// While JavaScript closes it can hold nothing more, so the references a late result carries are released again.
holdStatus = codeOf(PolyGlueStatus.ClosedAttachment);
const refusedPair = await failure(() => bridge.callStatic("_pair", 0, 9, false, false, () => {}, readPair((value) => Number(value))));
const refusedStream = await failure(() => bridge.stream(new BigUint64Array([0n, 0n, 0n, 5n]), "_take", 1, false, decode));
check([refusedPair, refusedStream].every((error) => error?.status === PolyGlueStatus.ClosedAttachment) && providerReleases.splice(0).join(",") === "21,22", "A closing JavaScript keeps no reference of a late result");
holdStatus = 0;

// Clearing the own service leaves the slot alone once another implementation took it over, even while a reference still keeps the replaced one.
const ownKey = bridge.setService("_set", provider);
const clearOwn = bridge.ownServiceClear("_holder", "_clear", ownKey);
clearOwn();
check(clearedSlots === 1, "A slot that still holds the implementation is cleared");
slotHolder = 8192;
clearOwn();
check(clearedSlots === 1, "A slot another implementation took over is left alone");
slotHolder = 4096;
host.polyglueDrop(ownKey);
clearOwn();
check(clearedSlots === 1, "An implementation at the address of a dropped one is left alone");

// A location with no folder fails like a missing binary and blocks no later load.
for (const location of ["data:application/wasm;base64,AA", "blob:nodedata:1234"]) {
    const unloaded = await failure(() => PolyGlue.load(new URL(location)));
    check(unloaded instanceof PolyGlueError && unloaded.status === PolyGlueStatus.MissingBinary, `A ${location} location fails as a missing binary`);
}

// An AbortSignal becomes a native source that aborting requests and the call releases.
const lent = [];
const controller = new AbortController();
check(bridge.cancellation(controller.signal, lent).length === 4 && cancelRequests.length === 0, "An open signal requests nothing");
controller.abort();
check(cancelRequests.length === 1, "Aborting requests cancellation");

for (const held of lent) {
    held.release();
}

check(cancelReleases.length === 1, "The call releases its source");
bridge.cancellation(AbortSignal.abort(), []);
check(cancelRequests.length === 2, "An aborted signal requests at once");
const notSignal = await failure(() => bridge.cancellation({}, []));
check(notSignal instanceof TypeError, "Only an AbortSignal is accepted");

// A native token reaches a JavaScript implementation as an AbortSignal.
const open = bridge.observeCancellation(new BigUint64Array([0n, 0n, 0n, 5n]), []);
check(!open.aborted, "An open token gives an open signal");
host.polyglueSignal(cancelObservers.get(5n));
await turn();
check(open.aborted && open.reason?.name === "AbortError", "A later cancellation aborts the signal");
check(bridge.observeCancellation(new BigUint64Array([0n, 0n, 0n, 7n]), []).aborted, "A token cancelled before the call aborts the signal before the implementation runs");

// Releasing an owner releases it once, and a later use fails as a stale handle.
const released = bridge.lend("_lend", provider);
const releasedTicket = bridge.words(released)[3];
released.release();
released.release();
check(providerReleases.splice(0).join(",") === `${releasedTicket}`, "A second release changes nothing");
const stale = await failure(() => bridge.words(released));
check(stale instanceof PolyGlueError && stale.status === PolyGlueStatus.StaleHandle, "A released owner is stale");

// Native code asks the bridge to create a class the IDL names. A missing creator names the language that has not declared it yet, a failing constructor reports its message and a missing export names the class.
function create(language, service, name) {
    const encoder = new TextEncoder();
    const identity = encoder.encode(service);
    const implementation = encoder.encode(name);
    const address = 200000;
    heap.set(identity, address);
    heap.set(implementation, address + identity.length);
    reports.length = 0;
    return host.polyglueCreate(language, address, identity.length, address + identity.length, implementation.length, 8);
}

const javascript = 6;
const dart = 5;
check(create(javascript, "kennel.Door", "JsDoor") === notReady && reports[0].message.includes("Door is implemented in JavaScript by JsDoor, and the app has not imported the generated module of kennel yet"), "A creator the app has not imported yet is not ready");
check(create(dart, "kennel.Door", "DartDoor") === notReady && reports[0].message.includes("Door is implemented in Dart by DartDoor, and no Dart code has used module kennel yet"), "A Dart Web creator names Dart");
let doors = 0;
declareCreator("kennel.Door", () => {
    doors += 1;
});
check(create(javascript, "kennel.Door", "JsDoor") === 0 && doors === 1, "A declared creator runs");
declareCreator("kennel.Gate", () => {
    throw new Error("the gate is stuck");
});
check(create(javascript, "kennel.Gate", "JsGate") === codeOf(PolyGlueStatus.ProviderFailed) && reports[0].message === "Creating JsGate for kennel.Gate failed: the gate is stuck", "A failing constructor reports its message");
declareCreator("kennel.Bowl", () => implementationClass({}, "./kennel-implementations.mjs", "JsBowl", "kennel.Bowl"));
check(create(javascript, "kennel.Bowl", "JsBowl") === codeOf(PolyGlueStatus.MissingService) && reports[0].message.includes("./kennel-implementations.mjs does not export the class JsBowl"), "A missing export names the class");

// The garbage collector releases an owner nobody released, and never one whose owner went to native code.
let droppedTicket = 0n;

function dropOwners() {
    droppedTicket = bridge.words(bridge.lend("_lend", provider))[3];
    callImplementation(transferTwo(false), 4);
}

if (typeof globalThis.gc !== "function") {
    throw new Error("Run this check with node --expose-gc");
}

dropOwners();

for (let attempt = 0; attempt < 200 && !providerReleases.includes(droppedTicket); attempt += 1) {
    globalThis.gc();
    await new Promise((resolve) => setTimeout(resolve, 10));
}

check(providerReleases.join(",") === `${droppedTicket}`, "The garbage collector releases an unreachable owner once and leaves a transferred one to native code");
console.log("WASM bridge logic passed");
