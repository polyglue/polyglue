import { dirname, resolve } from "node:path";
import { pathToFileURL } from "node:url";

// Drives the JavaScript bridge against a small fake module, so streams, cancellation and provider failures are checked without a compiled WebAssembly instance.
const [generatedPath] = process.argv.slice(2);
const support = resolve(dirname(resolve(generatedPath)), "support/wasm");
const { WasmBridge } = await import(pathToFileURL(resolve(support, "wasm-bridge.mjs")));
const { PolyGlueError } = await import(pathToFileURL(resolve(support, "polyglue-error.mjs")));
const { PolyGlueStatus, codeOf } = await import(pathToFileURL(resolve(support, "polyglue-status.mjs")));
const { declareCreator, implementationClass } = await import(pathToFileURL(resolve(support, "polyglue.mjs")));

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
const providerReleases = [];
const reports = [];
const destroyedDetails = [];
const detailsPart = (details, part) => (part === 0 ? "" : part === 1 ? reports[details - 1].phase : reports[details - 1].message);

const module = {
    HEAPU8: heap,
    _malloc: (size) => {
        const address = top;
        top += Math.ceil(size / 8) * 8 + 8;
        return address;
    },
    _free: () => {},
    _polyglue_wasm_abi: () => 5,
    _polyglue_wasm_bind_creators: () => 0,
    _check: () => 0,
    _polyglue_wasm_values_create: () => 0,
    _polyglue_wasm_execution_cancelled: (execution, output) => {
        heap[output] = 0;
        return 0;
    },
    _finish: (tokens, status) => {
        finished.push(status);
    },
    _polyglue_wasm_stream_create: (capacity, producerOutput, sourceOutput) => {
        const stream = { queue: [], demand: 0, subscribed: false, cancelled: false, ended: null, delivered: false, consumerWatch: null, producerWatch: null, source: nextTicket + 1n };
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
    _polyglue_wasm_stream_watch: (ticket, key, producer) => {
        const stream = streams.get(ticketAt(ticket));
        const side = producer ? "producerWatch" : "consumerWatch";
        stream[side] = key;

        if (producer ? producerReady(stream) : consumerReady(stream)) {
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
const released = bridge.adopt(new BigUint64Array([0n, 0n, 0n, 11n]));
released.release();
released.release();
check(providerReleases.join(",") === "11", "A second release changes nothing");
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
function dropOwners() {
    bridge.adopt(new BigUint64Array([0n, 0n, 0n, 12n]));
    bridge.transfer(bridge.adopt(new BigUint64Array([0n, 0n, 0n, 13n])));
}

if (typeof globalThis.gc !== "function") {
    throw new Error("Run this check with node --expose-gc");
}

dropOwners();

for (let attempt = 0; attempt < 200 && !providerReleases.includes(12n); attempt += 1) {
    globalThis.gc();
    await new Promise((resolve) => setTimeout(resolve, 10));
}

check(providerReleases.join(",") === "11,12", "The garbage collector releases an unreachable owner once and leaves a transferred one to native code");
console.log("WASM bridge logic passed");
