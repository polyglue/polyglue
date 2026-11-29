import { PolyGlueError } from "./polyglue-error.mjs";

const maxValueBytes = 64 * 1024 * 1024;
const typedArray = Object.getPrototypeOf(Uint8Array.prototype);
const arrayTag = Object.getOwnPropertyDescriptor(typedArray, Symbol.toStringTag).get;
const arrayLength = Object.getOwnPropertyDescriptor(typedArray, "byteLength").get;
const arrayBuffer = Object.getOwnPropertyDescriptor(typedArray, "buffer").get;
const bufferLength = Object.getOwnPropertyDescriptor(ArrayBuffer.prototype, "byteLength").get;
const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });

function checkSize(size) {
    if (size > maxValueBytes) {
        throw new PolyGlueError(10);
    }
}

function textSize(value, invalid) {
    if (typeof value !== "string") {
        throw new PolyGlueError(invalid);
    }

    let bytes = 0;

    for (let i = 0; i < value.length; i += 1) {
        const unit = value.charCodeAt(i);

        if (unit < 0x80) {
            bytes += 1;
        } else if (unit < 0x800) {
            bytes += 2;
        } else if (unit < 0xd800 || unit > 0xdfff) {
            bytes += 3;
        } else {
            const next = value.charCodeAt(i + 1);

            if (unit > 0xdbff || !(next >= 0xdc00 && next <= 0xdfff)) {
                throw new PolyGlueError(invalid);
            }

            i += 1;
            bytes += 4;
        }

        checkSize(bytes);
    }

    return bytes;
}

export function requireText(value) {
    textSize(value, 1);
    return value;
}

export function snapshotBytes(value, invalid = 1) {
    if (arrayTag.call(value) !== "Uint8Array") {
        throw new PolyGlueError(invalid);
    }

    checkSize(arrayLength.call(value));

    try {
        bufferLength.call(arrayBuffer.call(value));
        return new Uint8Array(value);
    } catch (error) {
        if (error instanceof TypeError) {
            throw new PolyGlueError(invalid);
        }

        throw error;
    }
}

export class ByteValues {
    #module;
    #handle;
    #descriptor;

    constructor(module, handle, descriptor) {
        this.#module = module;
        this.#handle = handle;
        this.#descriptor = descriptor;
    }

    writeText(index, value, invalid) {
        const size = textSize(value, invalid);
        const view = this.#allocate(index, size);
        const { read, written } = encoder.encodeInto(value, view);

        if (read !== value.length || written !== size) {
            throw new PolyGlueError(12);
        }
    }

    writeBytes(index, value, invalid) {
        const bytes = snapshotBytes(value, invalid);
        this.#allocate(index, bytes.length).set(bytes);
    }

    readText(index) {
        const view = this.#read(index);

        try {
            return decoder.decode(view);
        } catch (error) {
            if (error instanceof TypeError) {
                throw new PolyGlueError(2);
            }

            throw error;
        }
    }

    readBytes(index) {
        return new Uint8Array(this.#read(index));
    }

    #allocate(index, size) {
        const status = this.#module._pg_wasm_values_allocate(this.#handle, index, size, this.#descriptor);

        if (status !== 0) {
            throw new PolyGlueError(status);
        }

        return this.#view();
    }

    #read(index) {
        const status = this.#module._pg_wasm_values_read(this.#handle, index, this.#descriptor);

        if (status !== 0) {
            throw new PolyGlueError(status);
        }

        return this.#view();
    }

    #view() {
        const heap = this.#module.HEAPU8;
        const descriptor = new DataView(heap.buffer, heap.byteOffset + this.#descriptor, 8);
        const address = descriptor.getUint32(0, true);
        const length = descriptor.getUint32(4, true);

        if (length === 0) {
            return new Uint8Array();
        }

        if (address === 0 || length > maxValueBytes || length > heap.length - address) {
            throw new PolyGlueError(2);
        }

        return heap.subarray(address, address + length);
    }
}
