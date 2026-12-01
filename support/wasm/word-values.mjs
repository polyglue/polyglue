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

    return value;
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
