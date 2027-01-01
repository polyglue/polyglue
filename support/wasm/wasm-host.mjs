import { providerFailure } from "./failure.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus, codeOf } from "./polyglue-status.mjs";
import { WasmCompletion } from "./wasm-completion.mjs";
import { Output, View } from "./wasm-memory.mjs";

const tokenBytes = 32;
const viewBytes = 16;
const keyBytes = 56;
const contractBytes = 32;

// The fields of the structs in polyglue/wire.h.
const callFields = { arguments: 32, result: 48, owner: 64, details: 96, size: 104 };
const objectFields = { object: 4, attachment: 8, owner: 40, details: 72, size: 80 };
const requestFields = { method: 4, arguments: 8, reply: 24, completion: 32, details: 104 };
const keyFields = { contract: 16, tableSize: 48 };

const watches = { operation: 0, item: 1, demand: 2, departure: 3, cancellation: 4 };
const releases = { provider: "provider", weak: "weak", data: "data", stream: "stream", operation: "async_operation", value: "value" };

// Whether a token names nothing, as an empty weak reference and a result without memory do.
function isEmpty(token) {
    return token.every((byte) => byte === 0);
}

// One program of the page, which is its JavaScript or a program of Dart Web. It has its own attachment, objects and references, and shares the instance. A token is the 32 bytes that name an owner, and a block holds values in the format of polyglue/wire.h. Both are copies, which no growth of the memory moves.
export class WasmHost {
    #memory;
    #handlers;
    #watches = new Map();
    #accesses = new Map();
    #nextKey = 1;

    // The handlers reach the objects of the program: call(key, method, block, submit, completion), drop(key) and create(identity, implementation). A failure is what they throw.
    constructor(memory, language, handlers) {
        this.#memory = memory;
        this.#handlers = handlers;
        // The place of the host in native code, which tells its objects from the ones of another program.
        this.address = memory.scratch(8, (output) => {
            memory.require(memory.run("polyglue_wasm_host", language, output, output + 4), output + 4);
            return memory.numbers.getUint32(output, true);
        });
    }

    // The key of the object of this program that the 16 bytes after the token of an interface name, or 0 for the object of another program.
    keyOf(identity) {
        const place = new DataView(identity.buffer, identity.byteOffset, viewBytes);
        return Number(place.getBigUint64(0, true)) === this.address ? this.#memory.hosted(place.getUint32(8, true)).key : 0;
    }

    // The key of the object behind an owner of the interface with the given C name, or 0 for the object of another program.
    identify(prefix, owner) {
        return this.#memory.scratch(tokenBytes + viewBytes + 8, (address) => {
            const memory = this.#memory;
            const place = address + tokenBytes;
            memory.bytes.set(owner, address);
            memory.require(memory.run(`${prefix}_wire_identity`, address, place), place + viewBytes);
            return this.keyOf(memory.copy(place, viewBytes));
        });
    }

    // Fails when the binary was built from another version of the module.
    checkContract(prefix, digest) {
        this.#memory.scratch(contractBytes, (address) => {
            this.#memory.bytes.set(Uint8Array.from(digest.match(/../g), (byte) => parseInt(byte, 16)), address);

            if (this.#memory.run(`${prefix}_wire_contract`, address) !== 0) {
                throw new PolyGlueError(PolyGlueStatus.IncompatibleContract, { operation: "", phase: "call", message: `The app binary was built from another version of the ${prefix} module. Generate the code again and build the binary from it` });
            }
        });
    }

    // Runs a method of the module. The result borrows from its owner, which the caller releases after it read the block.
    call(name, self, block) {
        return this.#memory.scratch(callFields.size + block.length, (address) => {
            const memory = this.#memory;
            const data = address + callFields.size;

            if (self !== null) {
                memory.bytes.set(self, address);
            }

            memory.bytes.set(block, data);
            memory.writeView(address + callFields.arguments, data, block.length);
            memory.require(memory.run(name, address), address + callFields.details);
            const owner = memory.copy(address + callFields.owner, tokenBytes);
            return { bytes: memory.viewed(address + callFields.result), owner: isEmpty(owner) ? null : owner };
        });
    }

    // Starts an async method and returns its operation.
    start(name, self, block) {
        return this.call(name, self, block).owner;
    }

    // The result of a finished operation, or null when the method has none.
    take(operation, valued) {
        if (!valued) {
            this.#memory.call("polyglue_async_take", operation, 0, 0n, 0);
            return null;
        }

        return this.#block((view) => this.#memory.call("polyglue_async_take", operation, view, BigInt(viewBytes), new Output(tokenBytes)));
    }

    // Copies the bytes that a view names while their owner lives.
    #block(read) {
        const [view, owner] = read(new Output(viewBytes));
        const place = new DataView(view.buffer);
        return { bytes: this.#memory.copy(place.getUint32(0, true), Number(place.getBigUint64(8, true))), owner: isEmpty(owner) ? null : owner };
    }

    cancel(operation) {
        this.#memory.call("polyglue_async_cancel", operation);
    }

    // Makes an owner of the object or function of the program with the given key.
    implement(name, key) {
        return this.#memory.scratch(objectFields.size, (address) => {
            const memory = this.#memory;
            memory.bytes.set(this.#attachment(), address + objectFields.attachment);
            const object = memory.host(this.address, key);
            memory.numbers.setUint32(address, this.address, true);
            memory.numbers.setUint32(address + objectFields.object, object, true);

            try {
                memory.require(memory.run(name, address), address + objectFields.details);
            } catch (error) {
                memory.free(object);
                throw error;
            }

            return memory.copy(address + objectFields.owner, tokenBytes);
        });
    }

    #attachment() {
        return this.#memory.scratch(tokenBytes + 8, (address) => {
            this.#memory.require(this.#memory.run("polyglue_wasm_attachment", this.address, address), address + tokenBytes);
            return this.#memory.copy(address, tokenBytes);
        });
    }

    #context() {
        return this.#memory.call("polyglue_runtime_context", new Output(tokenBytes))[0];
    }

    // Marks a token that the program keeps, so its later uses fail once the program closed.
    hold(token) {
        this.#memory.call("polyglue_attachment_hold", this.#attachment(), token);
    }

    retain(kind, token) {
        return this.#memory.call(`polyglue_${releases[kind]}_retain`, token, new Output(tokenBytes))[0];
    }

    release(kind, token) {
        this.#memory.call(`polyglue_${releases[kind]}_release`, token);
    }

    weaken(owner) {
        return this.#memory.call("polyglue_provider_weaken", owner, new Output(tokenBytes))[0];
    }

    // A new owner of the object a weak reference names, or null when the object is gone.
    upgrade(weak) {
        const [owner, present] = this.#memory.call("polyglue_weak_upgrade", weak, new Output(tokenBytes), new Output(4));
        return present[0] === 0 ? null : owner;
    }

    // Whether the object behind an owner has the interface of the given C name.
    supports(prefix, owner) {
        const key = this.#key(prefix);

        try {
            this.#memory.call("polyglue_provider_supports", owner, key.slice(keyFields.contract, keyFields.tableSize), new DataView(key.buffer).getUint32(keyFields.tableSize, true));
            return true;
        } catch (error) {
            if (error.status === PolyGlueStatus.IncompatibleContract) {
                return false;
            }

            throw error;
        }
    }

    #key(prefix) {
        return this.#memory.scratch(keyBytes, (address) => {
            this.#memory.run(`${prefix}_wire_key`, address);
            return this.#memory.copy(address, keyBytes);
        });
    }

    setService(prefix, owner) {
        this.#memory.call("polyglue_service_set", this.#key(prefix), owner);
    }

    getService(prefix) {
        return this.#memory.call("polyglue_service_get", this.#key(prefix), new Output(tokenBytes))[0];
    }

    clearService(prefix) {
        this.#memory.call("polyglue_service_clear", this.#key(prefix));
    }

    containsService(prefix) {
        return this.#memory.call("polyglue_service_contains", this.#key(prefix), new Output(1))[0][0] !== 0;
    }

    // Calls ready once, after the code that runs now: with true when the awaited thing is there, and with false when the runtime dropped the watch.
    watch(kind, watched, ready) {
        const key = this.#allocateKey();
        this.#watches.set(key, ready);

        try {
            this.#memory.scratch(tokenBytes + 8, (address) => {
                const memory = this.#memory;
                const place = watched instanceof WasmCompletion ? watched.address : address;

                if (place === address) {
                    memory.bytes.set(watched, address);
                }

                memory.require(memory.run("polyglue_wasm_watch", this.address, key, watches[kind], place, address + tokenBytes), address + tokenBytes);
            });
        } catch (error) {
            this.#watches.delete(key);
            throw error;
        }
    }

    createStream(capacity) {
        const [producer, source] = this.#memory.call("polyglue_stream_create", this.#context(), capacity, new Output(tokenBytes), new Output(tokenBytes));
        return { producer, source };
    }

    subscribe(source) {
        return this.#memory.call("polyglue_stream_subscribe", source, new Output(tokenBytes))[0];
    }

    request(subscription, count) {
        this.#memory.call("polyglue_stream_request", subscription, BigInt(count));
    }

    // The next item of a stream as a block, null at its end and undefined while it has none.
    next(subscription) {
        let present = null;

        try {
            const item = this.#block((view) => {
                const [flag, ...rest] = this.#memory.call("polyglue_stream_take", subscription, new Output(1), view, BigInt(viewBytes), new Output(tokenBytes));
                present = flag[0] !== 0;
                return rest;
            });
            return present ? item : null;
        } catch (error) {
            if (error.status === PolyGlueStatus.NotReady) {
                return undefined;
            }

            throw error;
        }
    }

    cancelStream(subscription) {
        this.#memory.call("polyglue_stream_cancel", subscription);
    }

    // Offers an item, or answers false when the stream has no room for it yet.
    offer(producer, block) {
        try {
            this.#submit(block, (view) => this.#memory.call("polyglue_stream_offer", producer, view, BigInt(viewBytes)));
            return true;
        } catch (error) {
            if (error.status === PolyGlueStatus.NotReady) {
                return false;
            }

            throw error;
        }
    }

    // Gives native code the address of a view of the block.
    #submit(block, use) {
        return this.#memory.scratch(viewBytes + block.length, (address) => {
            this.#memory.bytes.set(block, address + viewBytes);
            this.#memory.writeView(address, address + viewBytes, block.length);
            return use(address);
        });
    }

    endStream(producer) {
        this.#memory.call("polyglue_stream_end", producer, 0);
    }

    failStream(producer, error) {
        const details = this.#memory.scratch(4, (address) => {
            this.#memory.publishDetails(address, codeOf(error.status), error.details);
            return this.#memory.numbers.getUint32(address, true);
        });

        if (details === 0) {
            this.#memory.call("polyglue_stream_end", producer, codeOf(error.status));
        } else {
            this.#memory.call("polyglue_stream_fail", producer, details);
        }
    }

    allocateData(size) {
        return this.#memory.call("polyglue_data_allocate", this.#context(), BigInt(size), new Output(tokenBytes))[0];
    }

    copyData(bytes) {
        return this.#memory.call("polyglue_data_copy", this.#context(), new View(bytes), new Output(tokenBytes))[0];
    }

    dataSize(data) {
        const [size] = this.#memory.call("polyglue_data_size", data, new Output(8));
        return Number(new DataView(size.buffer).getBigUint64(0, true));
    }

    sliceData(data, offset, length) {
        return this.#memory.call("polyglue_data_slice", data, BigInt(offset), BigInt(length), new Output(tokenBytes))[0];
    }

    readData(data) {
        return this.#access(data, false, (address, size) => this.#memory.copy(address, size));
    }

    writeData(data, offset, bytes) {
        this.#access(data, true, (address, size) => {
            if (offset > size || bytes.length > size - offset) {
                throw new PolyGlueError(PolyGlueStatus.InvalidArgument);
            }

            this.#memory.bytes.set(bytes, address + offset);
        });
    }

    dataCopyCount() {
        return this.#memory.scratch(16, (address) => {
            this.#memory.run("polyglue_data_copy_count_wire", address, address + 8);
            return { copies: Number(this.#memory.numbers.getBigUint64(address, true)), bytes: Number(this.#memory.numbers.getBigUint64(address + 8, true)) };
        });
    }

    // Runs a function while native code can reach the shared bytes, with the 16 bytes that name them in a block.
    borrowData(data, writable, use) {
        return this.#access(data, writable, (address, size) => {
            const place = new DataView(new ArrayBuffer(viewBytes));
            place.setBigUint64(0, BigInt(address), true);
            place.setBigUint64(8, BigInt(size), true);
            return use(new Uint8Array(place.buffer));
        });
    }

    #access(data, writable, use) {
        const key = this.#allocateKey();
        let result;
        let failure = null;
        this.#accesses.set(key, (address, size) => {
            try {
                result = use(address, size);
            } catch (error) {
                failure = { error };
            }
        });

        try {
            this.#memory.scratch(tokenBytes + 8, (address) => {
                this.#memory.bytes.set(data, address);
                this.#memory.require(this.#memory.run("polyglue_wasm_access", this.address, key, address, Number(writable), address + tokenBytes), address + tokenBytes);
            });
        } finally {
            this.#accesses.delete(key);
        }

        if (failure !== null) {
            throw failure.error;
        }

        return result;
    }

    // An owner of the bytes that a view in a block names. Revoke it when the call that lent them returns.
    lendData(view, writable) {
        const place = new DataView(view.buffer, view.byteOffset, viewBytes);
        return this.#memory.call("polyglue_data_lend", this.#context(), Number(place.getBigUint64(0, true)), place.getBigUint64(8, true), Number(writable), new Output(tokenBytes))[0];
    }

    revokeData(data) {
        this.#memory.call("polyglue_data_revoke", data);
    }

    // Closes the attachment of the program. Every reference it holds ends with it, and the next use opens a new attachment.
    close() {
        this.#memory.scratch(8, (details) => this.#memory.require(this.#memory.run("polyglue_wasm_close", this.address), details));
    }

    #allocateKey() {
        const key = this.#nextKey;

        if (key > 0xffffffff) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        this.#nextKey += 1;
        return key;
    }

    // Native code calls an object of the program.
    dispatch(key, request) {
        const memory = this.#memory;
        const method = memory.numbers.getUint32(request + requestFields.method, true);
        const reply = memory.numbers.getUint32(request + requestFields.reply, true);

        return this.#guard(request + requestFields.details, () => {
            const block = memory.viewed(request + requestFields.arguments);

            if (reply !== 0) {
                this.#handlers.call(key, method, block, (result) => this.#submit(result, (view) => memory.call("polyglue_submit", reply, view, BigInt(viewBytes))), null);
                return;
            }

            const completion = new WasmCompletion(memory, request + requestFields.completion);

            try {
                this.#handlers.call(key, method, block, null, completion);
            } catch (error) {
                completion.abandon();
                throw error;
            }
        });
    }

    drop(key) {
        this.#handlers.drop(key);
    }

    create(identity, implementation, detailsAt) {
        return this.#guard(detailsAt, () => this.#handlers.create(this.#memory.text(identity), this.#memory.text(implementation)));
    }

    signal(key, ready) {
        const watch = this.#watches.get(key);
        this.#watches.delete(key);

        if (watch !== undefined) {
            queueMicrotask(() => watch(ready));
        }
    }

    open(key, address, size) {
        this.#accesses.get(key)(address, size);
    }

    // No exception crosses native code, which gets the status and the details of a failure.
    #guard(detailsAt, run) {
        try {
            run();
            return 0;
        } catch (error) {
            const failure = providerFailure(error);
            const status = codeOf(failure.status);
            this.#memory.publishDetails(detailsAt, status, failure.details);
            return status;
        }
    }
}
