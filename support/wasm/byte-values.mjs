import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus, statusOf } from "./polyglue-status.mjs";

const maxValueBytes = 64 * 1024 * 1024;
const wordBytes = 8;
const maxListElements = maxValueBytes / 16;
const absentSlot = 0xffffffffffffffffn;
const typedArray = Object.getPrototypeOf(Uint8Array.prototype);
const arrayTag = Object.getOwnPropertyDescriptor(typedArray, Symbol.toStringTag).get;
const arrayLength = Object.getOwnPropertyDescriptor(typedArray, "byteLength").get;
const arrayBuffer = Object.getOwnPropertyDescriptor(typedArray, "buffer").get;
const bufferLength = Object.getOwnPropertyDescriptor(ArrayBuffer.prototype, "byteLength").get;
const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });
const littleEndian = new Uint8Array(new Uint16Array([1]).buffer)[0] === 1;

function checkSize(size, limit = maxValueBytes) {
    if (size > limit) {
        throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
    }
}

function textSize(value, invalid, limit = maxValueBytes) {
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

        checkSize(bytes, limit);
    }

    return bytes;
}

export function requireText(value) {
    textSize(value, PolyGlueStatus.InvalidArgument);
    return value;
}

export function snapshotBytes(value, invalid = PolyGlueStatus.InvalidArgument) {
    return snapshotArray(value, "Uint8Array", invalid);
}

export function snapshotArray(value, kind, invalid = PolyGlueStatus.InvalidArgument, limit = maxValueBytes) {
    const name = kind === "bool" ? "Uint8Array" : kind;
    const Type = globalThis[name];

    if (typeof Type !== "function" || arrayTag.call(value) !== name) {
        throw new PolyGlueError(invalid);
    }

    checkSize(arrayLength.call(value), limit);

    try {
        bufferLength.call(arrayBuffer.call(value));
        const copy = new Type(value);
        checkBooleanBytes(copy, kind, invalid);
        return copy;
    } catch (error) {
        if (error instanceof TypeError) {
            throw new PolyGlueError(invalid);
        }

        throw error;
    }
}

function listLength(value, invalid) {
    if (!Array.isArray(value)) {
        throw new PolyGlueError(invalid);
    }

    const length = value.length;
    if (!Number.isSafeInteger(length) || length < 0) {
        throw new PolyGlueError(invalid);
    }

    return length;
}

export function snapshotScalarList(value, kind, check, invalid = PolyGlueStatus.InvalidArgument, typed = false) {
    const length = listLength(value, invalid);
    const Type = kind === "bool" ? Uint8Array : globalThis[kind];
    checkSize(length * Type.BYTES_PER_ELEMENT);
    const copy = typed ? new Type(length) : new Array(length);

    for (let index = 0; index < length; index += 1) {
        if (!Object.hasOwn(value, index)) {
            throw new PolyGlueError(invalid);
        }

        try {
            copy[index] = check(value[index]);
        } catch (error) {
            if (error instanceof TypeError || error instanceof RangeError) {
                throw new PolyGlueError(invalid);
            }

            throw error;
        }
    }

    return copy;
}

function prepareValueList(value, text, invalid) {
    const length = listLength(value, invalid);
    checkSize(length, maxListElements);
    let size = (length + 1) * wordBytes;
    const items = new Array(length);

    for (let index = 0; index < length; index += 1) {
        if (!Object.hasOwn(value, index)) {
            throw new PolyGlueError(invalid);
        }

        const item = value[index];
        const remaining = maxValueBytes - size;

        if (text) {
            size += textSize(item, invalid, remaining);
            items[index] = item;
        } else {
            const copy = snapshotArray(item, "Uint8Array", invalid, remaining);
            size += copy.length;
            items[index] = copy;
        }
    }

    return { items, size };
}

export function snapshotValueList(value, text) {
    return prepareValueList(value, text, PolyGlueStatus.InvalidArgument).items;
}

function decodeText(view) {
    try {
        return decoder.decode(view);
    } catch (error) {
        if (error instanceof TypeError) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        throw error;
    }
}

function checkBooleanBytes(values, kind, invalid) {
    if (kind !== "bool") {
        return;
    }

    for (const value of values) {
        if (value > 1) {
            throw new PolyGlueError(invalid);
        }
    }
}

function convertByteOrder(bytes, width) {
    if (littleEndian || width === 1) {
        return;
    }

    for (let offset = 0; offset < bytes.length; offset += width) {
        for (let left = offset, right = offset + width - 1; left < right; left += 1, right -= 1) {
            const value = bytes[left];
            bytes[left] = bytes[right];
            bytes[right] = value;
        }
    }
}

// The byte values of a call live in linear memory, where native code allocates each slot and a descriptor publishes its address and size.
function nativeStore(module, handle, descriptor) {
    const view = () => {
        const heap = module.HEAPU8;
        const published = new DataView(heap.buffer, heap.byteOffset + descriptor, 8);
        const address = published.getUint32(0, true);
        const length = published.getUint32(4, true);

        if (length === 0) {
            return new Uint8Array();
        }

        if (address === 0 || length > maxValueBytes || length > heap.length - address) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        return heap.subarray(address, address + length);
    };

    return {
        allocate(index, size) {
            const status = module._polyglue_wasm_values_allocate(handle, index, size, descriptor);

            if (status !== 0) {
                throw new PolyGlueError(statusOf(status));
            }

            return view();
        },
        read(index) {
            const status = module._polyglue_wasm_values_read(handle, index, descriptor);

            if (status !== 0) {
                throw new PolyGlueError(statusOf(status));
            }

            return view();
        },
    };
}

// The byte values of one packed list element live in JavaScript until the whole list is packed into a single slot.
function packedStore(slots) {
    return {
        allocate(index, size) {
            const bytes = new Uint8Array(size);
            slots.set(index, bytes);
            return bytes;
        },
        read(index) {
            const bytes = slots.get(index);

            if (bytes === undefined) {
                throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
            }

            return bytes;
        },
    };
}

function packedWord(value) {
    const bytes = new Uint8Array(wordBytes);
    new DataView(bytes.buffer).setBigUint64(0, value, true);
    return bytes;
}

export class ByteValues {
    #store;

    constructor(store) {
        this.#store = store;
    }

    static native(module, handle, descriptor) {
        return new ByteValues(nativeStore(module, handle, descriptor));
    }

    // A list of records, a set or a map crosses as one packed value in the layout of polyglue::detail::RecordListWords: the element count, then each element's words and the bytes of each of its byte slots, with the largest word for an absent slot.
    writePacked(index, items, codec) {
        if (items.length > maxListElements) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        const chunks = [packedWord(BigInt(items.length))];
        let size = wordBytes;

        for (const item of items) {
            const words = new BigUint64Array(codec.width);
            const slots = new Map();
            codec.write(item, words, new ByteValues(packedStore(slots)));

            for (const word of words) {
                chunks.push(packedWord(word));
            }

            size += codec.width * wordBytes;

            for (const slot of codec.slots) {
                const bytes = slots.get(slot);
                chunks.push(packedWord(bytes === undefined ? absentSlot : BigInt(bytes.length)));
                size += wordBytes;

                if (bytes !== undefined) {
                    chunks.push(bytes);
                    size += bytes.length;
                }
            }

            checkSize(size);
        }

        const view = this.#store.allocate(index, size);
        let offset = 0;

        for (const chunk of chunks) {
            view.set(chunk, offset);
            offset += chunk.length;
        }
    }

    // Unpacks a value native code packed in the layout of writePacked, copying it out of linear memory before any element is decoded.
    readPacked(index, codec) {
        const packed = new Uint8Array(this.#store.read(index));
        const data = new DataView(packed.buffer);
        let position = 0;

        const next = () => {
            if (packed.length - position < wordBytes) {
                throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
            }

            const word = data.getBigUint64(position, true);
            position += wordBytes;
            return word;
        };

        const count = next();

        if (codec.width === 0 || count > BigInt(Math.floor((packed.length - position) / (codec.width * wordBytes)))) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        const items = new Array(Number(count));

        for (let item = 0; item < items.length; item += 1) {
            const words = new BigUint64Array(codec.width);

            for (let at = 0; at < codec.width; at += 1) {
                words[at] = next();
            }

            const slots = new Map();

            for (const slot of codec.slots) {
                const size = next();

                if (size === absentSlot) {
                    continue;
                }

                if (size > BigInt(packed.length - position)) {
                    throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
                }

                slots.set(slot, packed.subarray(position, position + Number(size)));
                position += Number(size);
            }

            items[item] = codec.read(words, new ByteValues(packedStore(slots)));
        }

        if (position !== packed.length) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        return items;
    }

    writeText(index, value, invalid) {
        const size = textSize(value, invalid);
        const view = this.#allocate(index, size);
        const { read, written } = encoder.encodeInto(value, view);

        if (read !== value.length || written !== size) {
            throw new PolyGlueError(PolyGlueStatus.InternalError);
        }
    }

    writeBytes(index, value, invalid) {
        const bytes = snapshotBytes(value, invalid);
        this.#allocate(index, bytes.length).set(bytes);
    }

    writeArray(index, value, kind, invalid) {
        const array = snapshotArray(value, kind, invalid);
        this.#writeScalarArray(index, array);
    }

    writeScalarList(index, value, kind, check, invalid) {
        const array = snapshotScalarList(value, kind, check, invalid, true);
        this.#writeScalarArray(index, array);
    }

    #writeScalarArray(index, array) {
        const bytes = new Uint8Array(array.buffer);
        convertByteOrder(bytes, array.BYTES_PER_ELEMENT);
        this.#allocate(index, bytes.length).set(bytes);
    }

    writeValueList(index, value, text, invalid) {
        const { items, size } = prepareValueList(value, text, invalid);
        const view = this.#allocate(index, size);
        const table = new DataView(view.buffer, view.byteOffset, view.length);
        const payload = view.subarray((items.length + 1) * wordBytes);
        let end = 0;
        table.setBigUint64(0, BigInt(items.length), true);

        for (let index = 0; index < items.length; index += 1) {
            const item = items[index];

            if (text) {
                const { read, written } = encoder.encodeInto(item, payload.subarray(end));

                if (read !== item.length) {
                    throw new PolyGlueError(PolyGlueStatus.InternalError);
                }

                end += written;
            } else {
                payload.set(item, end);
                end += item.length;
            }

            table.setBigUint64((index + 1) * wordBytes, BigInt(end), true);
        }
    }

    readText(index) {
        return decodeText(this.#read(index));
    }

    readBytes(index) {
        return new Uint8Array(this.#read(index));
    }

    readArray(index, kind) {
        const view = this.#read(index);
        const Type = kind === "bool" ? Uint8Array : globalThis[kind];
        const width = Type.BYTES_PER_ELEMENT;

        if (view.byteLength % width !== 0) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        const result = new Type(view.byteLength / width);
        const bytes = new Uint8Array(result.buffer);
        bytes.set(view);
        convertByteOrder(bytes, width);
        checkBooleanBytes(result, kind, PolyGlueStatus.InvalidDescriptor);
        return result;
    }

    readScalarList(index, kind) {
        const array = this.readArray(index, kind);
        return kind === "bool" ? Array.from(array, Boolean) : Array.from(array);
    }

    // An enum or flags list from native code is checked element by element, so an undeclared value fails as an invalid descriptor.
    readCheckedList(index, kind, check) {
        return Array.from(this.readArray(index, kind), (item) => {
            try {
                return check(item);
            } catch (error) {
                if (error instanceof TypeError || error instanceof RangeError) {
                    throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
                }

                throw error;
            }
        });
    }

    readValueList(index, text) {
        const view = this.#read(index);

        if (view.length < wordBytes) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        const table = new DataView(view.buffer, view.byteOffset, view.length);
        const count = Number(table.getBigUint64(0, true));
        const start = (count + 1) * wordBytes;

        if (count > maxListElements || start > view.length) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        const result = new Array(count);
        const payload = view.subarray(start);
        let offset = 0;

        for (let index = 0; index < count; index += 1) {
            const end = Number(table.getBigUint64((index + 1) * wordBytes, true));

            if (end < offset || end > payload.length) {
                throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
            }

            const item = payload.subarray(offset, end);
            result[index] = text ? decodeText(item) : new Uint8Array(item);
            offset = end;
        }

        if (offset !== payload.length) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        return result;
    }

    #allocate(index, size) {
        return this.#store.allocate(index, size);
    }

    #read(index) {
        return this.#store.read(index);
    }
}
