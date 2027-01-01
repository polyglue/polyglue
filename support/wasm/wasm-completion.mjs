import { codeOf } from "./polyglue-status.mjs";

const completionBytes = 72;
const viewBytes = 16;

// The right to finish an async call that native code made. Its memory is reserved when the call arrives, so a failure still reaches the caller when nothing is left to allocate.
export class WasmCompletion {
    #memory;
    #address;

    constructor(memory, address) {
        this.#memory = memory;
        this.#address = memory.allocate(completionBytes + viewBytes + 8);
        memory.bytes.copyWithin(this.#address, address, address + completionBytes);
    }

    // The address of the completion, for a watch.
    get address() {
        return this.#address;
    }

    // Finishes the call with the bytes of its result, or with null when it has none.
    complete(bytes) {
        if (bytes === null) {
            this.#run("complete", 0, 0n);
            return;
        }

        this.#memory.scratch(bytes.length, (data) => {
            this.#memory.bytes.set(bytes, data);
            this.#memory.writeView(this.#view, data, bytes.length);
            this.#run("complete", this.#view, BigInt(viewBytes));
        });
    }

    fail(error) {
        const message = new TextEncoder().encode(error.message);
        const data = this.#memory.reserve(message.length);
        this.#memory.bytes.set(data === 0 ? [] : message, data);
        this.#memory.writeView(this.#view, data, data === 0 ? 0 : message.length);

        try {
            this.#run("fail", codeOf(error.status), this.#view);
        } finally {
            this.#memory.free(data);
        }
    }

    cancelled() {
        this.#memory.bytes[this.#view] = 0;
        this.#run("cancelled", this.#view);
        return this.#memory.bytes[this.#view] !== 0;
    }

    // Gives the completion back. Nothing can use it afterwards.
    end() {
        try {
            this.#run("end");
        } finally {
            this.#memory.free(this.#address);
        }
    }

    // Forgets a completion whose call was refused, which stays with native code.
    abandon() {
        this.#memory.free(this.#address);
    }

    get #view() {
        return this.#address + completionBytes;
    }

    #run(name, ...values) {
        const detailsAt = this.#view + viewBytes;
        this.#memory.numbers.setUint32(detailsAt, 0, true);
        this.#memory.require(this.#memory.run(`polyglue_async_${name}_wire`, this.#address, ...values, detailsAt), detailsAt);
    }
}
