import { Reader } from "./reader.mjs";

// Every type of the IDL is an object with check(value), which returns the value as a record keeps it, write(writer, value) and read(reader). A type whose values JavaScript can change also has copy(value).

const littleEndian = new Uint8Array(new Uint16Array([1]).buffer)[0] === 1;
const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });
const canonicalUuid = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

function scalar(kind, Items, check) {
    return Object.freeze({ kind, Items, check, write: (writer, value) => writer.number(kind, check(value)), read: (reader) => reader.number(kind) });
}

function integer(kind, Items) {
    const [signed, bits] = [kind.startsWith("Int"), Items.BYTES_PER_ELEMENT * 8];
    const [least, most] = signed ? [-(2 ** (bits - 1)), 2 ** (bits - 1) - 1] : [0, 2 ** bits - 1];

    return scalar(kind, Items, (value) => {
        if (!Number.isInteger(value)) {
            throw new TypeError(`Expected a ${bits}-bit integer`);
        }

        if (value < least || value > most) {
            throw new RangeError(`The value is outside the ${signed ? "signed" : "unsigned"} ${bits}-bit integer range`);
        }

        // An integer has no negative zero.
        return value + 0;
    });
}

function wideInteger(kind, Items, bounded) {
    return scalar(kind, Items, (value) => {
        if (typeof value !== "bigint") {
            throw new TypeError("Expected a 64-bit bigint");
        }

        if (bounded(64, value) !== value) {
            throw new RangeError("The value is outside the 64-bit integer range");
        }

        return value;
    });
}

function number(value) {
    if (typeof value !== "number") {
        throw new TypeError("Expected a number");
    }

    return value;
}

export const int8 = integer("Int8", Int8Array);
export const uint8 = integer("Uint8", Uint8Array);
export const int16 = integer("Int16", Int16Array);
export const uint16 = integer("Uint16", Uint16Array);
export const int32 = integer("Int32", Int32Array);
export const uint32 = integer("Uint32", Uint32Array);
export const int64 = wideInteger("BigInt64", BigInt64Array, BigInt.asIntN);
export const uint64 = wideInteger("BigUint64", BigUint64Array, BigInt.asUintN);
export const float64 = scalar("Float64", Float64Array, number);

export const float32 = scalar("Float32", Float32Array, (value) => {
    const rounded = Math.fround(number(value));

    if (Number.isFinite(value) && !Number.isFinite(rounded)) {
        throw new RangeError("The value is outside the 32-bit float range");
    }

    return rounded;
});

export const bool = Object.freeze({
    kind: "Uint8",
    Items: Uint8Array,
    check(value) {
        if (typeof value !== "boolean") {
            throw new TypeError("Expected a boolean");
        }

        return value;
    },
    write: (writer, value) => writer.flag(bool.check(value)),
    read: (reader) => reader.flag(),
});

export const text = Object.freeze({
    check(value) {
        if (typeof value !== "string" || !value.isWellFormed()) {
            throw new TypeError("Expected a string without unpaired surrogates");
        }

        return value;
    },
    write(writer, value) {
        const bytes = encoder.encode(text.check(value));
        writer.count(bytes.length);
        writer.bytes(bytes);
    },
    read(reader) {
        const bytes = reader.bytes(reader.count());

        try {
            return decoder.decode(bytes);
        } catch {
            return Reader.require(false);
        }
    },
});

// A uuid is its canonical lowercase text, so equal identifiers are equal strings and work as keys.
export const uuid = Object.freeze({
    check(value) {
        if (typeof value !== "string" || !canonicalUuid.test(value)) {
            throw new TypeError("Expected a canonical lowercase uuid string");
        }

        return value;
    },
    write: (writer, value) => writer.bytes(Uint8Array.from(uuid.check(value).replaceAll("-", "").match(/../g), (byte) => parseInt(byte, 16))),
    read(reader) {
        const digits = Array.from(reader.bytes(16), (byte) => byte.toString(16).padStart(2, "0")).join("");
        return `${digits.slice(0, 8)}-${digits.slice(8, 12)}-${digits.slice(12, 16)}-${digits.slice(16, 20)}-${digits.slice(20)}`;
    },
});

// Numbers in one typed array. Bools are bytes that hold 0 or 1.
export function array(element) {
    const { kind, Items } = element;
    const width = Items.BYTES_PER_ELEMENT;
    const whole = littleEndian || width === 1;

    function check(value) {
        if (!ArrayBuffer.isView(value) || value[Symbol.toStringTag] !== Items.name) {
            throw new TypeError(`Expected a ${Items.name}`);
        }

        const copy = new Items(value);

        if (element === bool && copy.some((item) => item > 1)) {
            throw new RangeError("Expected the bytes 0 and 1");
        }

        return copy;
    }

    return Object.freeze({
        check,
        copy: (value) => new Items(value),
        write(writer, value) {
            const items = check(value);
            writer.count(items.length);

            if (whole) {
                writer.bytes(new Uint8Array(items.buffer));
            } else {
                items.forEach((item) => writer.number(kind, item));
            }
        },
        read(reader) {
            const count = reader.count();
            return whole ? new Items(reader.bytes(count * width).buffer) : Items.from({ length: count }, () => reader.number(kind));
        },
    });
}

export const bytes = array(uint8);
