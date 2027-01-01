import { currentHost } from "./javascript-host.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { Reference } from "./reference.mjs";

const tokenBytes = 32;

export const numberBytes = Object.freeze({ Int8: 1, Uint8: 1, Int16: 2, Uint16: 2, Int32: 4, Uint32: 4, BigInt64: 8, BigUint64: 8, Float32: 4, Float64: 8 });

// Reads the values of a block that native code wrote, one after the other.
export class Reader {
    #bytes;
    #numbers;
    #position = 0;
    #kept = [];

    // The ends collect what must end when the call that lent the block returns.
    constructor(bytes, ends) {
        this.ends = ends;
        this.#bytes = bytes;
        this.#numbers = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
    }

    // Reads the whole block and leaves no reference behind when a value in it fails.
    static read(bytes, use, ends = []) {
        const reader = new Reader(bytes, ends);

        try {
            const value = use(reader);
            Reader.require(reader.#position === bytes.length);
            return value;
        } catch (error) {
            for (const reference of reader.#kept) {
                reference.release();
            }

            throw error;
        }
    }

    static require(condition) {
        if (!condition) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }
    }

    number(kind) {
        return this.#numbers[`get${kind}`](this.#take(numberBytes[kind]), true);
    }

    count() {
        return this.number("Uint32");
    }

    // Whether the value that follows is there, or which branch of a result it is.
    flag() {
        const value = this.number("Uint8");
        Reader.require(value <= 1);
        return value === 1;
    }

    bytes(size) {
        const start = this.#take(size);
        return this.#bytes.slice(start, start + size);
    }

    token() {
        return this.bytes(tokenBytes);
    }

    // Remembers a reference that the values read so far own.
    keep(reference) {
        this.#kept.push(reference);
        return reference;
    }

    // Retains an owner that the block only lends.
    retain(kind, token) {
        return this.keep(Reference.keep(kind, currentHost().retain(kind, token)));
    }

    #take(size) {
        const start = this.#position;
        Reader.require(size <= this.#bytes.length - start);
        this.#position += size;
        return start;
    }
}
