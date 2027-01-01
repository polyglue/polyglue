import { PolyGlueData } from "../generated/support/wasm/polyglue.mjs";

import { TypeScriptEquality } from "./typescript-equality.mjs";

// Bytes that count up from the first one, and their sum.
export class TypeScriptBytes {
    static count(first: number, size: number): Uint8Array {
        return Uint8Array.from({ length: size }, (_, index) => first + index);
    }

    static create(first: number, size: number): PolyGlueData {
        const data = PolyGlueData.allocate(size);
        data.write(TypeScriptBytes.count(first, size));
        return data;
    }

    static are(data: PolyGlueData, first: number, size: number): boolean {
        return TypeScriptEquality.same(data.toBytes(), TypeScriptBytes.count(first, size));
    }

    static sum(data: PolyGlueData): number {
        return data.toBytes().reduce((total, byte) => total + byte, 0);
    }
}
