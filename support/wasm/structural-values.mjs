// The structural equality and hashing of generated records and variants. Object.is makes every NaN equal and +0 differ from -0, strings compare by their exact code units, and equal values always hash alike.
const floatBits = new DataView(new ArrayBuffer(8));

function combine(hash, value) {
    return (Math.imul(hash, 31) + value) | 0;
}

function sameEntries(left, right) {
    const keys = Object.keys(left);
    return keys.length === Object.keys(right).length && keys.every((key) => Object.hasOwn(right, key) && structurallyEqual(left[key], right[key]));
}

export function structurallyEqual(left, right) {
    if (Object.is(left, right)) {
        return true;
    }

    if (left === null || right === null || typeof left !== "object" || typeof right !== "object" || Object.getPrototypeOf(left) !== Object.getPrototypeOf(right)) {
        return false;
    }

    if (typeof left.equals === "function") {
        return left.equals(right);
    }

    if (left instanceof Date) {
        return Object.is(left.getTime(), right.getTime());
    }

    if (Array.isArray(left) || ArrayBuffer.isView(left)) {
        return left.length === right.length && Array.prototype.every.call(left, (value, index) => structurallyEqual(value, right[index]));
    }

    // Map and set keys are text, integers, bigints, booleans, enums or uuids, which the collection itself compares exactly.
    if (left instanceof Map) {
        return left.size === right.size && [...left].every(([key, value]) => right.has(key) && structurallyEqual(value, right.get(key)));
    }

    if (left instanceof Set) {
        return left.size === right.size && [...left].every((key) => right.has(key));
    }

    return sameEntries(left, right);
}

export function structuralHash(value) {
    switch (typeof value) {
        case "number":
            if (Number.isNaN(value)) {
                return 0x7ff80000;
            }

            floatBits.setFloat64(0, value);
            return combine(floatBits.getInt32(0), floatBits.getInt32(4));
        case "bigint":
            return combine(Number(BigInt.asIntN(32, value >> 32n)), Number(BigInt.asIntN(32, value)));
        case "string":
            return [...value].reduce((hash, character) => combine(hash, character.codePointAt(0)), value.length);
        case "boolean":
            return value ? 1231 : 1237;
        default:
            break;
    }

    if (value === null || value === undefined) {
        return 0;
    }

    if (typeof value.hashCode === "function") {
        return value.hashCode();
    }

    if (value instanceof Date) {
        return structuralHash(value.getTime());
    }

    if (Array.isArray(value) || ArrayBuffer.isView(value)) {
        return Array.prototype.reduce.call(value, (hash, element) => combine(hash, structuralHash(element)), value.length);
    }

    // A collection adds one hash per entry, so its hash never depends on the order of the entries.
    if (value instanceof Map) {
        return [...value].reduce((hash, [key, element]) => (hash + combine(structuralHash(key), structuralHash(element))) | 0, value.size);
    }

    if (value instanceof Set) {
        return [...value].reduce((hash, key) => (hash + structuralHash(key)) | 0, value.size);
    }

    return Object.keys(value)
        .sort()
        .reduce((hash, key) => combine(combine(hash, structuralHash(key)), structuralHash(value[key])), 0);
}
