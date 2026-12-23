import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { polyglueRuntime } from "./polyglue.mjs";

// Only the support code creates PolyGlueData, so a token always belongs to a live bridge. Every module of an app has its own support copy, so the first one defines the class for all of them, the owners live on the global object and a buffer from one module crosses through another.
const classKey = globalThis.Symbol.for("polyglue.data-class");
const creation = globalThis.Symbol.for("polyglue.data-creation");
const ownersKey = globalThis.Symbol.for("polyglue.data");
globalThis[ownersKey] ??= new globalThis.WeakMap();
const owners = globalThis[ownersKey];

function ownerOf(data) {
    const owner = owners.get(data);

    if (owner === undefined) {
        throw new globalThis.TypeError("Expected a PolyGlueData");
    }

    return owner;
}

/**
 * A reference to shared native bytes. A call lends them to native code without copying, and native code that keeps them holds its own reference.
 *
 * The garbage collector releases the reference when nothing uses this object. Call release() to free large buffers at once.
 */
globalThis[classKey] ??= class PolyGlueData {
    constructor(key, bridge, token) {
        if (key !== creation) {
            throw new globalThis.TypeError("Create a PolyGlueData with PolyGlueData.allocate or PolyGlueData.copyOf");
        }

        owners.set(this, { bridge, token });
        globalThis.Object.freeze(this);
    }

    /** New zero-filled storage of the given size. */
    static allocate(size) {
        const bridge = polyglueRuntime("PolyGlueData");
        return new PolyGlueData(creation, bridge, bridge.allocateData(size));
    }

    /** An explicit snapshot of the bytes. The runtime counts it as one copy. */
    static copyOf(bytes) {
        if (!(bytes instanceof globalThis.Uint8Array)) {
            throw new globalThis.TypeError("Expected a Uint8Array");
        }

        const bridge = polyglueRuntime("PolyGlueData");
        return new PolyGlueData(creation, bridge, bridge.copyData(bytes));
    }

    /** The copies the runtime has made since the process started, and their total size in bytes. */
    static copyCount() {
        return polyglueRuntime("PolyGlueData").dataCopyCount();
    }

    /** The number of bytes. */
    get size() {
        const { bridge, token } = ownerOf(this);
        return bridge.dataSize(token);
    }

    /** A reference to a range of the same storage, so the bytes are not copied. */
    slice(offset, length) {
        const { bridge, token } = ownerOf(this);
        return new PolyGlueData(creation, bridge, bridge.sliceData(token, offset, length));
    }

    /** An explicit copy of the bytes into a new Uint8Array. */
    toBytes() {
        const { bridge, token } = ownerOf(this);
        return bridge.readData(token);
    }

    /** Copies the bytes of a Uint8Array into the storage at an offset. Bytes past the end throw InvalidArgument, and bytes another owner also holds are read-only and throw InvalidState. */
    write(bytes, offset = 0) {
        if (!(bytes instanceof globalThis.Uint8Array)) {
            throw new globalThis.TypeError("Expected a Uint8Array");
        }

        const { bridge, token } = ownerOf(this);
        bridge.writeData(token, offset, bytes);
    }

    /** Releases this reference at once. A second call does nothing, and a later use throws a PolyGlueError with StaleHandle. The storage lives on while a slice or native code still refers to it. */
    release() {
        ownerOf(this).token.release();
    }
};

export const PolyGlueData = globalThis[classKey];

// Takes over the DataRef owner a call result or a stream item carries.
function adoptData(bridge, words, offset) {
    return new PolyGlueData(creation, bridge, bridge.adoptData(words.subarray(offset, offset + 4)));
}

// Borrows a view native code lent a JavaScript implementation. The view ends when the call returns, so a later use throws StaleHandle. Generated code calls it.
export function borrowData(bridge, words, offset) {
    return new PolyGlueData(creation, bridge, bridge.borrow(words.subarray(offset, offset + 4)));
}

// Retains a DataRef native code lent a JavaScript implementation, so the implementation may keep it after its call.
function retainData(bridge, words, offset) {
    return new PolyGlueData(creation, bridge, bridge.retainData(words.subarray(offset, offset + 4)));
}

// The owner words of a new reference a JavaScript implementation hands its native caller, which owns it from then on.
function transferData(bridge, value) {
    const { bridge: owner, token } = ownerOf(value);

    if (owner !== bridge) {
        throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
    }

    return bridge.transfer(bridge.retainData(bridge.words(token)));
}

// The owner words of a buffer a call lends to native code. A buffer of another PolyGlue instance cannot cross.
export function lendData(bridge, value) {
    const { bridge: owner, token } = ownerOf(value);

    if (owner !== bridge) {
        throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
    }

    return bridge.words(token);
}

// Takes the DataRef owner native code transferred to a caller, or retains the one it lent a JavaScript implementation, as the exchange of the call decides. Generated code calls it.
export function receiveData(exchange, words, offset) {
    return exchange.implementation ? retainData(exchange.bridge, words, offset) : adoptData(exchange.bridge, words, offset);
}

// The owner words of a DataRef a caller lends for the call, or of a new reference a JavaScript implementation hands its native caller, as the exchange of the call decides. Generated code calls it.
export function sendData(exchange, value) {
    return exchange.implementation ? transferData(exchange.bridge, value) : lendData(exchange.bridge, value);
}

// Checks that a record field holds a PolyGlueData, so a wrong value fails when the record is built. Generated code calls it.
export function requireData(value) {
    ownerOf(value);
    return value;
}
