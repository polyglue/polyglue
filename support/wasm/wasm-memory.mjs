import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus, statusOf } from "./polyglue-status.mjs";

const decoder = new TextDecoder();
const encoder = new TextEncoder();
const viewBytes = 16;

// Room for an output of a native function, whose bytes the call returns.
export class Output {
    constructor(size) {
        this.size = size;
    }
}

// Bytes that a native function takes as an address and a size.
export class View {
    constructor(bytes) {
        this.bytes = typeof bytes === "string" ? encoder.encode(bytes) : bytes;
        this.size = viewBytes + this.bytes.length;
    }
}

function aligned(size) {
    return (size + 7) & ~7;
}

// The linear memory of the app binary and its functions. Memory that grows detaches the older views of it, so every access takes the current one.
export class WasmMemory {
    #module;

    constructor(module) {
        this.#module = module;
    }

    get bytes() {
        return this.#module.HEAPU8;
    }

    get numbers() {
        return new DataView(this.#module.HEAPU8.buffer);
    }

    has(name) {
        return typeof this.#module[`_${name}`] === "function";
    }

    // Runs a function whose arguments are numbers and addresses.
    run(name, ...values) {
        if (!this.has(name)) {
            throw new PolyGlueError(PolyGlueStatus.IncompatibleContract, { operation: "", phase: "call", message: `The app binary has no ${name}. Build it from the same IDL as the scripts` });
        }

        return this.#module[`_${name}`](...values);
    }

    // An address, or 0 when no memory is left.
    reserve(size) {
        return this.#module._malloc(Math.max(size, 1)) >>> 0;
    }

    allocate(size) {
        const address = this.reserve(size);

        if (address === 0) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        return address;
    }

    free(address) {
        this.#module._free(address);
    }

    // Zeroed scratch memory for one call.
    scratch(size, use) {
        const address = this.allocate(size);

        try {
            this.bytes.fill(0, address, address + size);
            return use(address);
        } finally {
            this.free(address);
        }
    }

    copy(address, size) {
        return this.bytes.slice(address, address + size);
    }

    // The bytes that a view in memory names.
    viewed(address) {
        return this.copy(this.numbers.getUint32(address, true), Number(this.numbers.getBigUint64(address + 8, true)));
    }

    // Names an object of the page for native code: the host that has it, and its key there.
    host(host, key) {
        const object = this.allocate(8);
        this.numbers.setUint32(object, host, true);
        this.numbers.setUint32(object + 4, key, true);
        return object;
    }

    hosted(object) {
        return { host: this.numbers.getUint32(object, true), key: this.numbers.getUint32(object + 4, true) };
    }

    text(address) {
        return decoder.decode(this.viewed(address));
    }

    writeView(address, data, size) {
        this.numbers.setUint32(address, data, true);
        this.numbers.setBigUint64(address + 8, BigInt(size), true);
    }

    // Calls a function of the runtime, which returns a status and takes the place for its error details last. A struct crosses as the address of its bytes, and the call returns the bytes of its outputs.
    call(name, ...values) {
        const places = [];
        let size = 8;

        for (const value of values) {
            places.push(size);
            size += typeof value === "object" ? aligned(value.size ?? value.length) : 0;
        }

        return this.scratch(size, (address) => {
            const numbers = values.map((value, index) => this.#place(value, address + places[index]));
            this.require(this.run(`${name}_wire`, ...numbers, address), address);
            return values.flatMap((value, index) => (value instanceof Output ? [this.copy(address + places[index], value.size)] : []));
        });
    }

    #place(value, address) {
        if (value instanceof View) {
            this.writeView(address, address + viewBytes, value.bytes.length);
            this.bytes.set(value.bytes, address + viewBytes);
        } else if (value instanceof Uint8Array) {
            this.bytes.set(value, address);
        }

        return typeof value === "object" ? address : value;
    }

    // Throws the failure of a call, whose details it takes from the given place.
    require(status, detailsAt) {
        if (status !== 0) {
            throw new PolyGlueError(statusOf(status), this.#takeDetails(this.numbers.getUint32(detailsAt, true)));
        }
    }

    #takeDetails(details) {
        if (details === 0) {
            return null;
        }

        try {
            const [operation, phase, message] = ["operation", "phase", "message"].map((part) =>
                this.scratch(viewBytes, (address) => {
                    this.run(`polyglue_error_details_${part}_wire`, address, details);
                    return this.text(address);
                }),
            );
            return Object.freeze({ operation, phase, message });
        } finally {
            this.run("polyglue_error_details_destroy_wire", details);
        }
    }

    // Writes the details of a failure to the given place. Without memory for them the failure still has its status.
    publishDetails(detailsAt, code, { operation, phase, message }) {
        const texts = [operation, phase, message].map((text) => encoder.encode(text));
        const size = 3 * viewBytes + texts.reduce((total, text) => total + text.length, 0);
        const address = this.reserve(size);

        if (address === 0) {
            return;
        }

        let data = address + 3 * viewBytes;

        texts.forEach((text, index) => {
            this.writeView(address + index * viewBytes, data, text.length);
            this.bytes.set(text, data);
            data += text.length;
        });
        this.run("polyglue_error_details_publish_wire", detailsAt, code, address, address + viewBytes, address + 2 * viewBytes);
        this.free(address);
    }
}
