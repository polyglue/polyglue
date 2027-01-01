import { PolyGlueData } from "../generated/support/wasm/polyglue.mjs";

// Bytes that count up from the first one, and their sum.
export class JavaScriptBytes {
    static count(first, size) {
        return new Uint8Array(size).map((_, index) => first + index);
    }

    static create(first, size) {
        return PolyGlueData.copyOf(JavaScriptBytes.count(first, size));
    }

    static are(data, first, size) {
        return data.size === size && data.toBytes().every((byte, index) => byte === first + index);
    }

    static sum(data) {
        let total = 0;

        for (const byte of data.toBytes()) {
            total += byte;
        }

        return total;
    }
}
