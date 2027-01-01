import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";

import { JavaScriptBytes } from "./javascript-bytes.mjs";
import { JavaScriptGate } from "./javascript-gate.mjs";

// The partner that JavaScript implements for views and shared bytes.
export class JavaScriptBufferPartner {
    #gate = new JavaScriptGate();
    #view = null;
    #kept = null;

    checksum(data) {
        this.#view = data;
        return JavaScriptBytes.sum(data);
    }

    readsOldView() {
        try {
            return this.#view.size >= 0;
        } catch (error) {
            if (error.status !== PolyGlueStatus.StaleHandle) {
                throw error;
            }
        }

        return false;
    }

    advance(data) {
        const bytes = data.toBytes();
        bytes.forEach((byte, index) => data.write(new Uint8Array([byte + 1]), index));
    }

    keep(data) {
        this.drop();
        this.#kept = data;
    }

    keepSlice(data, offset, length) {
        this.keep(data.slice(offset, length));
        data.release();
    }

    kept() {
        return this.#kept;
    }

    drop() {
        this.#kept?.release();
        this.#kept = null;
    }

    create(first, size) {
        this.keep(JavaScriptBytes.create(first, size));
        return this.#kept;
    }

    async sumWhenOpen(data) {
        await this.#gate.passed();

        try {
            return JavaScriptBytes.sum(data);
        } finally {
            data.release();
        }
    }

    open() {
        this.#gate.open();
    }
}
