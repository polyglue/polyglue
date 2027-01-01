import { Payment } from "../generated/js/pairs.mjs";

// Compares two values of any type that crosses. Records compare with the equals that PolyGlue generates, and the plain values around them compare here.
export class JavaScriptEquality {
    static same(left, right) {
        if (Object.is(left, right)) {
            return true;
        }

        if (left === null || right === null || typeof left !== "object" || typeof right !== "object") {
            return false;
        }

        if (typeof left.equals === "function") {
            return left.equals(right);
        }

        if ("tag" in left) {
            return Payment.equals(left, right);
        }

        if ("ok" in left) {
            return left.ok === right.ok && JavaScriptEquality.same(left.value, right.value) && JavaScriptEquality.same(left.error, right.error);
        }

        if (left.constructor !== right.constructor) {
            return false;
        }

        if (left instanceof Date) {
            return left.getTime() === right.getTime();
        }

        if (left instanceof Set) {
            return left.symmetricDifference(right).size === 0;
        }

        if (left instanceof Map) {
            return left.size === right.size && left.entries().every(([key, item]) => right.has(key) && JavaScriptEquality.same(item, right.get(key)));
        }

        return JavaScriptEquality.sameItems(left, right);
    }

    static sameItems(left, right) {
        return left.length === right.length && left.every((item, index) => JavaScriptEquality.same(item, right[index]));
    }
}
