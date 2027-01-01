// Compares two values of any type that crosses. Numbers compare by their bits, every NaN is equal, and models compare by their content.
export class TypeScriptEquality {
    static same(left: unknown, right: unknown): boolean {
        if (Object.is(left, right)) {
            return true;
        }

        if (typeof left !== "object" || typeof right !== "object" || left === null || right === null || Object.getPrototypeOf(left) !== Object.getPrototypeOf(right)) {
            return false;
        }

        if (left instanceof Date && right instanceof Date) {
            return left.getTime() === right.getTime();
        }

        if (left instanceof Map && right instanceof Map) {
            return left.size === right.size && [...left].every(([key, value]) => right.has(key) && TypeScriptEquality.same(value, right.get(key)));
        }

        if (left instanceof Set && right instanceof Set) {
            return left.size === right.size && [...left].every((value) => right.has(value));
        }

        const entries = new Map(Object.entries(left));
        const others = Object.entries(right);
        return entries.size === others.length && others.every(([key, value]) => entries.has(key) && TypeScriptEquality.same(entries.get(key), value));
    }
}
