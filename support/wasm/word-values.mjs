import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";

const floatBits = new DataView(new ArrayBuffer(8));

export function requireBoolean(value) {
    if (typeof value !== "boolean") {
        throw new TypeError("Expected a boolean");
    }

    return value;
}

export function decodeBoolean(word) {
    if (word !== 0n && word !== 1n) {
        throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
    }

    return word === 1n;
}

export function decodeOptional(tag, read) {
    if (tag === 0n) {
        return null;
    }

    if (tag !== 1n) {
        throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
    }

    return read();
}

// A business result is a tagged object, so its own ok flag decides which branch crosses, and a malformed result is a caller error, not a business error.
export function requireResult(value) {
    if (value === null || typeof value !== "object" || (value.ok !== true && value.ok !== false)) {
        throw new TypeError("Expected a result object with a boolean ok");
    }

    return value;
}

// Adds a payload to a frozen value. A payload with mutable storage, such as bytes, reads as a copy every time, so no caller changes the value that holds it.
export function protectedPayload(target, name, payload, copy) {
    return Object.freeze(Object.defineProperty(target, name, copy === null ? { enumerable: true, value: payload } : { enumerable: true, get: () => copy(payload) }));
}

// A result kept inside a record or a list is copied into a frozen result whose active branch is checked, so no caller changes it later. A void success has no check, and a payload that cannot change has no copy.
export function snapshotResult(value, success, failure, copyFailure = null, copySuccess = null) {
    const result = requireResult(value);

    if (!result.ok) {
        return protectedPayload({ ok: false }, "error", failure(result.error), copyFailure);
    }

    return success === null ? Object.freeze({ ok: true }) : protectedPayload({ ok: true }, "value", success(result.value), copySuccess);
}

export function decodeResult(tag, success, failure) {
    if (tag === 0n) {
        return success();
    }

    if (tag !== 1n) {
        throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
    }

    return failure();
}

export function requireRecord(value, instances, name) {
    if (!instances.has(value)) {
        throw new TypeError(`Expected a ${name} record`);
    }

    return value;
}

// A callback value is a function: a JavaScript function or one a PolyGlue call returned.
export function requireFunction(value, name) {
    if (typeof value !== "function") {
        throw new TypeError(`Expected a ${name} function`);
    }

    return value;
}

// An interface value is an object: a JavaScript implementation or a proxy a PolyGlue call returned.
export function requireObject(value, name) {
    if (value === null || typeof value !== "object") {
        throw new TypeError(`Expected a ${name}`);
    }

    return value;
}

export function requireInteger(value, width, signed) {
    if (width === 64 ? typeof value !== "bigint" : !Number.isInteger(value)) {
        throw new TypeError(`Expected a ${width}-bit ${width === 64 ? "bigint" : "integer"}`);
    }

    const exact = BigInt(value);
    const bounded = signed ? BigInt.asIntN(width, exact) : BigInt.asUintN(width, exact);

    if (exact !== bounded) {
        throw new RangeError(`Value is outside the ${width}-bit integer range`);
    }

    // An integer has no negative zero, so -0 becomes the 0 that native code reads.
    return width === 64 ? value : value + 0;
}

export function decodeInteger(word, width, signed) {
    const value = signed ? BigInt.asIntN(width, word) : BigInt.asUintN(width, word);
    return width === 64 ? value : Number(value);
}

export function requireFloat(value, width) {
    if (typeof value !== "number") {
        throw new TypeError("Expected a floating-point number");
    }

    const rounded = width === 32 ? Math.fround(value) : value;

    if (Number.isFinite(value) && !Number.isFinite(rounded)) {
        throw new RangeError("Finite value is outside the float32 range");
    }

    return rounded;
}

export function encodeFloat(value, width) {
    const checked = requireFloat(value, width);

    if (width === 32) {
        floatBits.setFloat32(0, checked);
        return BigInt(floatBits.getUint32(0));
    }

    floatBits.setFloat64(0, checked);
    return floatBits.getBigUint64(0);
}

export function decodeFloat(word, width) {
    if (width === 32) {
        if (word < 0n || word > 0xffffffffn) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        floatBits.setUint32(0, Number(word));
        return floatBits.getFloat32(0);
    }

    floatBits.setBigUint64(0, word);
    return floatBits.getFloat64(0);
}

// A list of records crosses from an array, and each element is checked when it is written.
export function requireArray(value) {
    if (!Array.isArray(value)) {
        throw new TypeError("Expected an array");
    }

    return value;
}

// A set and a map cross from their own JavaScript types. Keys are primitives, so host equality already matches canonical key equality.
export function requireSet(value) {
    if (!(value instanceof globalThis.Set)) {
        throw new TypeError("Expected a Set");
    }

    return Array.from(value);
}

export function requireMap(value) {
    if (!(value instanceof globalThis.Map)) {
        throw new TypeError("Expected a Map");
    }

    return Array.from(value);
}

// A list stored in a record is a frozen copy whose every element is checked.
export function requireList(value, check) {
    return Object.freeze(Array.from(requireArray(value), (item) => check(item)));
}

export function requireKeys(value, check) {
    return new globalThis.Set(requireSet(value).map((item) => check(item)));
}

export function requireEntries(value, checkKey, checkValue) {
    return new globalThis.Map(requireMap(value).map(([key, item]) => [checkKey(key), checkValue(item)]));
}

// Native code never repeats a key, so a repeated key from native code is an invalid descriptor, with no last-wins policy.
export function decodeSet(items) {
    const set = new globalThis.Set(items);

    if (set.size !== items.length) {
        throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
    }

    return set;
}

export function decodeMap(entries) {
    const map = new globalThis.Map(entries);

    if (map.size !== entries.length) {
        throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
    }

    return map;
}

const canonicalUuid = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

// A uuid is its canonical lowercase text, so equal identifiers are equal strings and work as exact set and map keys.
export function requireUuid(value) {
    if (typeof value !== "string" || !canonicalUuid.test(value)) {
        throw new TypeError("Expected a canonical lowercase uuid string");
    }

    return value;
}

// The two words hold bytes 0 to 7 and 8 to 15 in network order, each most significant byte first.
export function encodeUuid(value) {
    const digits = requireUuid(value).replaceAll("-", "");
    return [BigInt.asUintN(64, BigInt(`0x${digits.slice(0, 16)}`)), BigInt.asUintN(64, BigInt(`0x${digits.slice(16)}`))];
}

export function decodeUuid(high, low) {
    const digits = BigInt.asUintN(64, high).toString(16).padStart(16, "0") + BigInt.asUintN(64, low).toString(16).padStart(16, "0");
    return `${digits.slice(0, 8)}-${digits.slice(8, 12)}-${digits.slice(12, 16)}-${digits.slice(16, 20)}-${digits.slice(20)}`;
}
