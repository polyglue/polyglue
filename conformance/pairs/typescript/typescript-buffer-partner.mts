import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import type { PolyGlueData } from "../generated/support/wasm/polyglue.mjs";
import { BufferPartner } from "../generated/js/pairs.mjs";

import { TypeScriptBytes } from "./typescript-bytes.mjs";
import { TypeScriptGate } from "./typescript-gate.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// The partner that TypeScript implements for views and shared bytes.
export class TypeScriptBufferPartner extends BufferPartner {
    readonly gate = new TypeScriptGate();
    view: PolyGlueData | null = null;
    stored: PolyGlueData | null = null;

    checksum(data: PolyGlueData): number {
        this.view = data;
        return TypeScriptBytes.sum(data);
    }

    readsOldView(): boolean {
        const view = TypeScriptBufferPartner.present(this.view);
        return TypeScriptRecorder.failure(() => view.toBytes()) !== PolyGlueStatus.StaleHandle;
    }

    advance(data: PolyGlueData): void {
        data.write(data.toBytes().map((byte) => byte + 1));
    }

    keep(data: PolyGlueData): void {
        this.drop();
        this.stored = data;
    }

    keepSlice(data: PolyGlueData, offset: number, length: number): void {
        this.keep(data.slice(offset, length));
        data.release();
    }

    kept(): PolyGlueData {
        return TypeScriptBufferPartner.present(this.stored);
    }

    drop(): void {
        this.stored?.release();
        this.stored = null;
    }

    create(first: number, size: number): PolyGlueData {
        this.keep(TypeScriptBytes.create(first, size));
        return this.kept();
    }

    async sumWhenOpen(data: PolyGlueData): Promise<number> {
        await this.gate.passed();
        const sum = TypeScriptBytes.sum(data);
        data.release();
        return sum;
    }

    open(): void {
        this.gate.open();
    }

    static present(data: PolyGlueData | null): PolyGlueData {
        if (data === null) {
            throw new Error("The TypeScript partner holds no bytes");
        }

        return data;
    }
}
