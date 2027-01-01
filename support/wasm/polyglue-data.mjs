import { currentHost } from "./javascript-host.mjs";
import { Reference } from "./reference.mjs";

function requireSize(value) {
    if (!Number.isSafeInteger(value) || value < 0) {
        throw new RangeError("Expected a size that is a whole number from 0");
    }

    return value;
}

function requireBytes(value) {
    if (!(value instanceof Uint8Array)) {
        throw new TypeError("Expected a Uint8Array");
    }

    return value;
}

function open(token) {
    return new Reference("data", token).bind(Object.freeze(Object.create(PolyGlueData.prototype)));
}

// A reference to shared native bytes, which a call lends to native code without a copy.
export class PolyGlueData {
    constructor() {
        throw new TypeError("Create a PolyGlueData with PolyGlueData.allocate or PolyGlueData.copyOf");
    }

    static allocate(size) {
        return open(currentHost("PolyGlueData").allocateData(requireSize(size)));
    }

    static copyOf(bytes) {
        return open(currentHost("PolyGlueData").copyData(requireBytes(bytes)));
    }

    static copyCount() {
        return currentHost("PolyGlueData").dataCopyCount();
    }

    get size() {
        return currentHost().dataSize(Reference.of(this).token);
    }

    slice(offset, length) {
        return open(currentHost().sliceData(Reference.of(this).token, requireSize(offset), requireSize(length)));
    }

    toBytes() {
        return currentHost().readData(Reference.of(this).token);
    }

    write(bytes, offset = 0) {
        currentHost().writeData(Reference.of(this).token, requireSize(offset), requireBytes(bytes));
    }

    release() {
        Reference.of(this).release();
    }
}

function check(value) {
    if (!(value instanceof PolyGlueData)) {
        throw new TypeError("Expected a PolyGlueData");
    }

    return value;
}

export const dataRef = Object.freeze({
    check,
    write: (writer, value) => writer.bytes(Reference.of(check(value)).token),
    read: (reader) => reader.keep(new Reference("data", currentHost().retain("data", reader.token()))).bind(Object.freeze(Object.create(PolyGlueData.prototype))),
});

// Bytes that a caller lends for one call, which end with it.
function view(writable) {
    return Object.freeze({
        check,
        write: (writer, value) => writer.view(Reference.of(check(value)).token, writable),
        read(reader) {
            const token = currentHost().lendData(reader.bytes(16), writable);
            const reference = new Reference("data", token);
            reader.ends.push(() => {
                reference.forget();
                currentHost().revokeData(token);
            });
            return reference.bind(Object.freeze(Object.create(PolyGlueData.prototype)));
        },
    });
}

export const dataView = view(false);
export const mutableDataView = view(true);
