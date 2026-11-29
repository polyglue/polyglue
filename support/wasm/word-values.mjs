import { PolyGlueError } from "./polyglue-error.mjs";

export function requireBoolean(value) {
    if (typeof value !== "boolean") {
        throw new TypeError("Expected a boolean");
    }

    return value;
}

export function decodeBoolean(word) {
    if (word !== 0n && word !== 1n) {
        throw new PolyGlueError(2);
    }

    return word === 1n;
}

export function requireRecord(value, instances, name) {
    if (!instances.has(value)) {
        throw new TypeError(`Expected a ${name} record`);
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
