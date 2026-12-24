import { ByteValues } from "./byte-values.mjs";
import { readUnadapted } from "./external-conversion.mjs";
import { failureMessage, isAbort } from "./failure-message.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus, codeOf, statusOf } from "./polyglue-status.mjs";

export const abiVersion = 6;
const tokenWidth = 4;
const ticketWord = 3;
const providerRelease = "_polyglue_wasm_provider_release";
const dataRelease = "_polyglue_wasm_data_release";
const weakRelease = "_polyglue_wasm_weak_release";
const wordBytes = 8;
const providerFailed = codeOf(PolyGlueStatus.ProviderFailed);
const conversionFailed = codeOf(PolyGlueStatus.ConversionFailed);
const statusLast = codeOf(PolyGlueStatus.MissingBinary);
const notTerminal = new Set([codeOf(PolyGlueStatus.DrainPending), codeOf(PolyGlueStatus.NotReady)]);
const notReady = codeOf(PolyGlueStatus.NotReady);
const cancelled = codeOf(PolyGlueStatus.Cancelled);
const streamItem = 1;
// What a stream watch waits for, as the native side numbers it: an item for a subscription, demand for a producer or the reader of a producer leaving.
const itemSignal = 0;
const demandSignal = 1;
const departureSignal = 2;
const streamWindow = 16;
const attachments = new WeakSet();
const detailsEncoder = new TextEncoder();
const detailsDecoder = new TextDecoder("utf-8");
const attachmentsByToken = new WeakMap();
const creatorsKey = Symbol.for("polyglue.creators");
const dartLanguage = 5;

// The status a failed JavaScript implementation reports: its own PolyGlue status when that is a terminal failure, cancelled for an abort, and provider failed otherwise.
function failureCode(error) {
    if (error instanceof PolyGlueError) {
        const code = codeOf(error.status);
        return code > 0 && code <= statusLast && !notTerminal.has(code) ? code : providerFailed;
    }

    return isAbort(error) ? codeOf(PolyGlueStatus.Cancelled) : providerFailed;
}

// A value of a JavaScript implementation that cannot be encoded is the implementation failing, whatever error the encoder raised. Only an adapter that rejects the value keeps its own status.
function encodingFailure(error) {
    if (error instanceof PolyGlueError && error.status === PolyGlueStatus.ConversionFailed) {
        return error;
    }

    return new PolyGlueError(PolyGlueStatus.ProviderFailed, { operation: "", phase: "provider", message: failureMessage(error) });
}

// Why no creator exists yet for a class the IDL names. Dart Web declares its creators when an isolate first uses the module, and JavaScript when the app imports the module.
function unready(language, service, name) {
    const dot = service.lastIndexOf(".");
    const module = service.slice(0, dot);

    if (language === dartLanguage) {
        return `${service.slice(dot + 1)} is implemented in Dart by ${name}, and no Dart code has used module ${module} yet. Use the module from Dart before native code calls this service, or set the service in its slot`;
    }

    return `${service.slice(dot + 1)} is implemented in JavaScript by ${name}, and the app has not imported the generated module of ${module} yet. Import it before native code calls this service, or set the service in its slot`;
}

// A buffer size or offset is a safe non-negative integer, so it converts to a 64-bit native size exactly.
function requireSize(value) {
    if (!Number.isSafeInteger(value) || value < 0) {
        throw new RangeError("Expected a non-negative safe integer size");
    }

    return value;
}

function check(status) {
    if (status !== 0) {
        throw new PolyGlueError(statusOf(status));
    }
}

export class WasmBridge {
    #module;
    #tokens = new WeakMap();
    #providers = new Map();
    #observers = new Map();
    #streams = new FinalizationRegistry((source) => source.release());
    #operations = new Map();
    #scopes = [];
    // The owners each result being encoded hands to native code, innermost last. They stay with JavaScript until native code accepts the whole result.
    #transfers = [];
    // The owners of the value being read: the first pass adopts them in order, and a second pass takes them in the same order.
    #adoption = null;
    // Every owning token is registered here, so the garbage collector releases its native owner once no proxy or callback references the token. The held value is the token's entry, which never references the token, and the collector cannot report a status.
    #owners = new FinalizationRegistry((entry) => this.#module[entry.releasePoint](...entry.words));
    #nextKey = 1;

    // Instantiates the app binary once. Each module checks its own contract on its first call, so the modules of one app share this instance.
    static async load(factory, options) {
        const bridge = new WasmBridge();
        const module = await factory({
            ...options,
            polyglueDispatch: (key, operation, input, width, inputHandle, output, resultWidth, outputHandle, details) => bridge.#dispatch(key, operation, input, width, inputHandle, output, resultWidth, outputHandle, details),
            polyglueDrop: (key) => bridge.#providers.delete(key),
            polyglueSignal: (key) => bridge.#signal(key),
            polyglueSettle: (key) => bridge.#settle(key),
            polyglueCreate: (language, identity, identitySize, implementation, implementationSize, details) => bridge.#create(language, identity, identitySize, implementation, implementationSize, details),
        });

        if (module?._polyglue_wasm_abi?.() !== abiVersion || !(module.HEAPU8 instanceof Uint8Array)) {
            throw new PolyGlueError(PolyGlueStatus.IncompatibleAbi);
        }

        if (attachments.has(module)) {
            throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
        }

        bridge.#module = module;
        attachments.add(module);
        check(module._polyglue_wasm_bind_creators());
        return bridge;
    }

    // Checks that the instance links the native glue a module's JavaScript was generated with.
    checkContract(contract) {
        if (this.#module[contract.entry]?.(...contract.words) !== 0) {
            throw new PolyGlueError(PolyGlueStatus.IncompatibleContract);
        }
    }

    // Sets a JavaScript implementation in a service slot and returns the key of its provider.
    setService(entryPoint, dispatch) {
        const key = this.#allocateKey();
        this.#providers.set(key, dispatch);
        const status = this.#module[entryPoint](key);

        if (status !== 0) {
            this.#providers.delete(key);
            throw new PolyGlueError(statusOf(status));
        }

        return key;
    }

    // The key of the provider a lent token names.
    providerKey(token) {
        return this.#find(token).key;
    }

    // The function that clears a slot while it still holds the provider just set under the key. The address of a provider identifies it only while it lives, so a dropped provider never matches a later one at the same address.
    ownServiceClear(holderPoint, clearPoint, key) {
        const holder = this.#module[holderPoint]();
        return () => {
            if (this.#providers.has(key) && this.#module[holderPoint]() === holder) {
                this.changeService(clearPoint);
            }
        };
    }

    // Stores a reference that already reaches native code. The slot retains its own reference, so the caller keeps and releases the token as before.
    putService(entryPoint, token) {
        const words = this.#find(token).words;

        this.#withWords(tokenWidth, (address) => {
            this.#write(address, words);
            check(this.#module[entryPoint](address));
        });
    }

    getService(entryPoint) {
        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module[entryPoint](output));
            return this.#hold(this.#remember(output));
        });
    }

    // Binds a JavaScript implementation as a provider for one call. The caller releases the returned owner when the call ends, and native code keeps the provider alive only while it holds its own reference.
    lend(entryPoint, dispatch) {
        const key = this.#allocateKey();
        this.#providers.set(key, dispatch);

        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            const status = this.#module[entryPoint](key, output);

            if (status !== 0) {
                this.#providers.delete(key);
                throw new PolyGlueError(statusOf(status));
            }

            return this.#token(this.#read(output, tokenWidth), false, providerRelease, key);
        });
    }

    // Retains an owner that native code lends to a JavaScript implementation for one call, so the implementation may keep it until it releases it or the garbage collector does.
    retain(words) {
        return this.#hold(this.retainCopy(words));
    }

    // A new owner that JavaScript hands on to native code, so JavaScript does not hold it.
    retainCopy(words) {
        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module._polyglue_wasm_provider_retain(...words, output));
            return this.#remember(output);
        });
    }

    // Borrows an owner that native code lends for the current dispatch only. The token expires when the dispatch returns and never releases the owner.
    borrow(words) {
        const scope = this.#scopes.at(-1);

        if (scope === undefined) {
            throw new PolyGlueError(PolyGlueStatus.InvalidState);
        }

        const token = this.#token(words.slice(0, tokenWidth), true);
        scope.push(token);
        return token;
    }

    // A retained native callback keeps its owner until release or until the function is garbage collected, because the function holds the token.
    keep(callable, token) {
        Object.defineProperty(callable, "release", { value: () => token.release() });
        return callable;
    }

    // Writes the owner of a token into a result for native code, which owns it once the whole result is written.
    transfer(token) {
        const transfers = this.#transfers.at(-1);

        if (transfers === undefined) {
            throw new PolyGlueError(PolyGlueStatus.InvalidState);
        }

        const words = this.words(token);
        transfers.push(token);
        return words;
    }

    // Writes one result of a JavaScript implementation. Native code takes over the owners in it when the write returns, and a write that fails releases those it already prepared.
    #transferring(write) {
        const transfers = [];
        this.#transfers.push(transfers);

        try {
            const written = write();

            for (const token of transfers.splice(0)) {
                this.#tokens.delete(token);
                this.#owners.unregister(token);
            }

            return written;
        } finally {
            this.#transfers.pop();

            for (const token of transfers) {
                token.release();
            }
        }
    }

    // Takes over an owner that a native call returned in its result words.
    adopt(words) {
        return this.#adoptOwner(words, providerRelease);
    }

    // Takes over a DataRef owner that native code wrote into call words. The garbage collector releases it when no PolyGlueData references the token.
    adoptData(words) {
        return this.#adoptOwner(words, dataRelease);
    }

    #adoptOwner(words, releasePoint) {
        const adoption = this.#adoption;

        if (adoption.next < adoption.owners.length) {
            adoption.next += 1;
            return adoption.owners[adoption.next - 1];
        }

        const token = this.#token(words.slice(0, tokenWidth), false, releasePoint);
        adoption.owners.push(token);
        adoption.next += 1;
        return token;
    }

    // Reads a value native code hands over. The first pass adopts every owner in it and leaves external types as their representations. Only a value that holds an external type is read again, with its adapters, so an adapter that fails finds no owner left behind.
    #receive(words, values, decode) {
        const outer = this.#adoption;
        const adoption = { owners: [], next: 0 };
        this.#adoption = adoption;

        try {
            const { value, adapted } = readUnadapted(() => decode(words, values));

            for (const token of adoption.owners) {
                this.#hold(token);
            }

            if (!adapted) {
                return value;
            }

            adoption.next = 0;
            return decode(words, values);
        } catch (error) {
            for (const token of adoption.owners) {
                token.release();
            }

            throw error;
        } finally {
            this.#adoption = outer;
        }
    }

    // New zero-filled shared storage in the process runtime.
    allocateData(size) {
        const length = requireSize(size);

        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module._polyglue_wasm_data_allocate(BigInt(length), output));
            return this.#token(this.#read(output, tokenWidth), false, dataRelease);
        });
    }

    // Copies the bytes into new shared storage through scratch memory, so linear memory holds the only copy native code sees.
    copyData(bytes) {
        return this.#withBytes(bytes.length, (address) => {
            this.#module.HEAPU8.set(bytes, address);

            return this.#withWords(tokenWidth, (output) => {
                this.#write(output, new BigUint64Array(tokenWidth));
                check(this.#module._polyglue_wasm_data_copy(address, bytes.length, output));
                return this.#token(this.#read(output, tokenWidth), false, dataRelease);
            });
        });
    }

    dataSize(token) {
        const words = this.#find(token).words;

        return this.#withWords(1, (output) => {
            check(this.#module._polyglue_wasm_data_size(...words, output));
            return Number(this.#read(output, 1)[0]);
        });
    }

    sliceData(token, offset, length) {
        const words = this.#find(token).words;
        const start = requireSize(offset);
        const count = requireSize(length);

        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module._polyglue_wasm_data_slice(...words, BigInt(start), BigInt(count), output));
            return this.#token(this.#read(output, tokenWidth), false, dataRelease);
        });
    }

    // An explicit copy of the bytes into a new Uint8Array. A size that changes between the two native calls fails instead of truncating.
    readData(token) {
        const size = this.dataSize(token);
        const words = this.#find(token).words;

        return this.#withBytes(size, (address) => {
            check(this.#module._polyglue_wasm_data_read(...words, address, size));
            return this.#module.HEAPU8.slice(address, address + size);
        });
    }

    // Copies the bytes into the shared storage at an offset through scratch memory.
    writeData(token, offset, bytes) {
        const words = this.#find(token).words;
        const start = requireSize(offset);

        this.#withBytes(bytes.length, (address) => {
            this.#module.HEAPU8.set(bytes, address);
            check(this.#module._polyglue_wasm_data_write(...words, BigInt(start), address, bytes.length));
        });
    }

    // A new owner of the DataRef in the given words, so a JavaScript implementation keeps one its caller lent, or hands one to its caller.
    retainData(words) {
        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module._polyglue_wasm_data_retain(...words.slice(0, tokenWidth), output));
            return this.#token(this.#read(output, tokenWidth), false, dataRelease);
        });
    }

    // A weak ticket for the implementation an owning token names. The garbage collector releases the ticket when no PolyGlueWeakRef references it.
    weaken(token) {
        const words = this.words(token);

        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module._polyglue_wasm_weak_weaken(...words, output));
            return this.#hold(this.#token(this.#read(output, tokenWidth), false, weakRelease));
        });
    }

    // A new owning token of the implementation a weak ticket names while it lives, or null after its last owner has gone.
    upgradeWeak(token) {
        const words = this.words(token);

        return this.#withWords(tokenWidth + 1, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth + 1));
            check(this.#module._polyglue_wasm_weak_upgrade(...words, output));
            const result = this.#read(output, tokenWidth + 1);
            return result[tokenWidth] === 0n ? null : this.#hold(this.#token(result.slice(0, tokenWidth)));
        });
    }

    // Takes over a weak ticket that native code wrote into call words, or null for an empty ticket, which names no implementation.
    adoptWeak(words) {
        return words[ticketWord] === 0n ? null : this.#adoptOwner(words, weakRelease);
    }

    // A new weak ticket for the one in the given words, so a JavaScript implementation keeps one its caller lent. An empty ticket stays empty.
    retainWeak(words) {
        const token = this.retainWeakCopy(words);
        return token === null ? null : this.#hold(token);
    }

    // A new weak ticket that JavaScript hands on to native code, so JavaScript does not hold it.
    retainWeakCopy(words) {
        if (words[ticketWord] === 0n) {
            return null;
        }

        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module._polyglue_wasm_weak_retain(...words.slice(0, tokenWidth), output));
            return this.#token(this.#read(output, tokenWidth), false, weakRelease);
        });
    }

    dataCopyCount() {
        return this.#withWords(2, (output) => {
            check(this.#module._polyglue_wasm_data_copy_count(output));
            const [copies, bytes] = this.#read(output, 2);
            return { copies: Number(copies), bytes: Number(bytes) };
        });
    }

    // Turns an AbortSignal into a native cancellation source for one call. The token words go into the call, and the call releases the source when it or its promise settles. Aborting only requests cancellation and grants no other authority.
    cancellation(signal, lent) {
        if (!(signal instanceof AbortSignal)) {
            throw new TypeError("Expected an AbortSignal");
        }

        const [source, token] = this.#withWords(tokenWidth * 2, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth * 2));
            check(this.#module._polyglue_wasm_cancel_source_create(output, output + tokenWidth * wordBytes));
            return [this.#read(output, tokenWidth), this.#read(output + tokenWidth * wordBytes, tokenWidth)];
        });
        const request = () => this.#module._polyglue_wasm_cancel_source_request(...source);

        if (signal.aborted) {
            request();
        } else {
            signal.addEventListener("abort", request, { once: true });
        }

        lent.push({
            release: () => {
                signal.removeEventListener("abort", request);
                this.#module._polyglue_wasm_cancel_token_release(...token);
                this.#module._polyglue_wasm_cancel_source_release(...source);
            },
        });
        return token;
    }

    // Gives a JavaScript implementation an AbortSignal for the cancellation token native code lends to its call. A token already cancelled aborts the signal before the implementation runs, and a later cancellation aborts it in a microtask.
    observeCancellation(words, lent) {
        const controller = new AbortController();
        const key = this.#allocateKey();
        this.#observers.set(key, () => controller.abort());

        try {
            const [observer, requested] = this.#withWords(tokenWidth * 2 + 1, (address) => {
                const observerAt = address + tokenWidth * wordBytes;
                const requestedAt = observerAt + tokenWidth * wordBytes;
                this.#write(address, words);
                this.#write(observerAt, new BigUint64Array(tokenWidth + 1));
                check(this.#module._polyglue_wasm_cancel_requested(address, requestedAt));
                const already = this.#module.HEAPU8[requestedAt] !== 0;
                check(this.#module._polyglue_wasm_cancel_observe(key, address, observerAt));
                return [this.#read(observerAt, tokenWidth), already];
            });

            lent.push({
                release: () => {
                    this.#observers.delete(key);
                    this.#module._polyglue_wasm_cancel_observer_release(...observer);
                },
            });

            if (requested) {
                controller.abort();
            }
        } catch (error) {
            this.#observers.delete(key);
            throw error;
        }

        return controller.signal;
    }

    // A native stream as an AsyncIterable. Iterating it subscribes once, keeps a window of demand and takes items in order. Ending the loop early cancels the subscription, and a stream that is never iterated releases its source when it is garbage collected.
    stream(words, takePoint, width, values, decode) {
        const source = { words: words.slice(0, tokenWidth), released: false, release: () => this.#releaseTicket(source) };
        this.#holdStream(source.words);
        const stream = {
            [Symbol.asyncIterator]: () => {
                if (source.released) {
                    throw new PolyGlueError(PolyGlueStatus.InvalidState);
                }

                const subscription = this.#withWords(tokenWidth * 2, (address) => {
                    this.#write(address, source.words);
                    this.#write(address + tokenWidth * wordBytes, new BigUint64Array(tokenWidth));
                    check(this.#module._polyglue_wasm_stream_subscribe(address, address + tokenWidth * wordBytes));
                    return this.#read(address + tokenWidth * wordBytes, tokenWidth);
                });
                source.release();
                this.#streams.unregister(stream);
                this.#holdStream(subscription);
                return this.#iterate(subscription, takePoint, width, values, decode);
            },
        };
        this.#streams.register(stream, source, stream);
        return stream;
    }

    // Pumps a JavaScript AsyncIterable into a new native stream and returns the source words for native code, which owns the source. Upstream work starts only after a subscriber asks for items, and a cancelled subscription returns the iterator.
    produce(iterable, offerPoint, width, values, encode) {
        const iterator = iterable?.[Symbol.asyncIterator]?.();

        if (typeof iterator?.next !== "function") {
            throw new TypeError("Expected an AsyncIterable");
        }

        const [producer, source] = this.#withWords(tokenWidth * 2, (address) => {
            this.#write(address, new BigUint64Array(tokenWidth * 2));
            check(this.#module._polyglue_wasm_stream_create(streamWindow, address, address + tokenWidth * wordBytes));
            return [this.#read(address, tokenWidth), this.#read(address + tokenWidth * wordBytes, tokenWidth)];
        });
        this.#pump(producer, iterator, offerPoint, width, values, encode);
        return source;
    }

    async #pump(producer, iterator, offerPoint, width, values, encode) {
        let status = 0;
        let failure = null;
        // The iterator still has work to end: it was never asked, waits for an item or yielded one.
        let open = true;
        let left = false;
        let leave = () => {};
        let departure = null;

        try {
            departure = this.#watchStream(producer, departureSignal, () => {
                left = true;
                leave();
            });

            for (;;) {
                await this.#watchStream(producer, demandSignal).ready;

                if (left) {
                    break;
                }

                open = false;
                // The reader may leave while the source still waits for its next item, which then has nobody to reach.
                const item = await new Promise((resolve, reject) => {
                    leave = () => resolve(null);
                    Promise.resolve(iterator.next()).then(resolve, reject);
                });
                open = item === null || !item.done;

                if (item === null || item.done) {
                    break;
                }

                let offered = this.#offer(producer, offerPoint, width, values, encode, item.value);

                while (offered === notReady) {
                    await this.#watchStream(producer, demandSignal).ready;
                    offered = this.#offer(producer, offerPoint, width, values, encode, item.value);
                }

                if (offered === cancelled) {
                    left = true;
                    break;
                }

                check(offered);
            }
        } catch (error) {
            status = failureCode(error);
            failure = error;
        } finally {
            departure?.cancel();

            // An iterator that did not finish runs its cleanup now, as when a for await loop ends early. A stream whose reader left does not wait for it, because an async generator runs it only after the item it still waits for.
            if (open) {
                const returned = this.#returnIterator(iterator);

                if (!left) {
                    await returned;
                }
            }

            // A subscriber that cancelled already ended the stream, so only a producer that finished or failed ends it, and a failure passes its message to the reader.
            if (!left && failure !== null && status !== cancelled) {
                this.#withFailure(status, failure, (details) => this.#module._polyglue_wasm_stream_fail(...producer, status, details));
            } else if (!left) {
                this.#module._polyglue_wasm_stream_end(...producer, status);
            }

            this.#module._polyglue_wasm_stream_release(...producer);
        }
    }

    // The outcome of the stream is already decided, so a failure of the cleanup does not replace it.
    async #returnIterator(iterator) {
        try {
            await iterator.return?.();
        } catch {
            // The stream reports the failure that ended it.
        }
    }

    // Publishes the details of a JavaScript failure and hands their address to native code, which takes them. Without memory for them the address is zero, and the failure still carries its status.
    #withFailure(status, error, use) {
        const slot = this.#module._malloc(4) >>> 0;

        if (slot === 0) {
            use(0);
            return;
        }

        try {
            new Uint32Array(this.#module.HEAPU8.buffer, slot, 1)[0] = 0;
            this.#reportFailure(slot, status, error);
            use(new Uint32Array(this.#module.HEAPU8.buffer, slot, 1)[0]);
        } finally {
            this.#module._free(slot);
        }
    }

    // An item the producer yielded that cannot be encoded is the producer failing, so it ends the stream.
    #offer(producer, offerPoint, width, values, encode, value) {
        return this.#withWords(tokenWidth + width + 1, (address) => this.#withValues(values ? width : 0, (inputHandle) => {
            const itemAt = address + tokenWidth * wordBytes;
            const descriptor = values ? itemAt + width * wordBytes : 0;
            const words = new BigUint64Array(width);
            let settle = null;

            // An item that lends references returns how to release them, which runs once native code has copied the item.
            try {
                settle = encode(value, words, ByteValues.native(this.#module, inputHandle, descriptor)) ?? null;
            } catch (error) {
                throw encodingFailure(error);
            }

            try {
                this.#write(address, producer);
                this.#write(itemAt, words);
                return this.#module[offerPoint](address, itemAt, inputHandle);
            } finally {
                settle?.();
            }
        }));
    }

    #iterate(subscription, takePoint, width, values, decode) {
        let done = false;
        let waiting = null;
        let credits = 0;
        let queue = Promise.resolve();
        const finish = () => {
            if (!done) {
                done = true;
                this.#module._polyglue_wasm_stream_release(...subscription);
            }
        };
        const step = async () => {
            if (done) {
                return { done: true, value: undefined };
            }

            try {
                if (credits === 0) {
                    check(this.#module._polyglue_wasm_stream_request(...subscription, streamWindow));
                    credits = streamWindow;
                }

                while (!done) {
                    const event = this.#take(subscription, takePoint, width, values, decode);

                    if (event === null) {
                        waiting = this.#watchStream(subscription, itemSignal);
                        await waiting.ready;
                        continue;
                    }

                    if (event.kind === streamItem) {
                        credits -= 1;
                        return { done: false, value: event.value };
                    }

                    finish();

                    if (event.status !== 0) {
                        throw new PolyGlueError(statusOf(event.status), event.details);
                    }

                }
            } catch (error) {
                finish();
                throw error;
            }

            return { done: true, value: undefined };
        };
        const iterator = {
            next: () => {
                queue = queue.then(step, step);
                return queue;
            },
            return: async () => {
                if (!done) {
                    this.#module._polyglue_wasm_stream_cancel(...subscription);
                    finish();
                    // Native code drops the watch of a cancelled reader, so a step that still waits ends here.
                    waiting?.cancel();
                }

                return { done: true, value: undefined };
            },
            [Symbol.asyncIterator]: () => iterator,
        };
        return iterator;
    }

    // Takes one event, or null when the stream has nothing yet. The header holds the kind and status of the event, then the details of a failed end, which JavaScript adopts.
    #take(subscription, takePoint, width, values, decode) {
        return this.#withWords(tokenWidth + 2 + width + 1, (address) => this.#withValues(values ? width : 0, (outputHandle) => {
            const headerAt = address + tokenWidth * wordBytes;
            const resultAt = headerAt + 2 * wordBytes;
            const descriptor = values ? resultAt + width * wordBytes : 0;
            this.#write(address, subscription);
            this.#write(headerAt, new BigUint64Array(2 + width));
            const status = this.#module[takePoint](address, headerAt, resultAt, outputHandle);

            if (status === notReady) {
                return null;
            }

            check(status);
            const header = this.#view(headerAt, 2);
            const kind = header.getUint32(0, true);
            const eventStatus = header.getUint32(4, true);
            const details = this.#adoptDetails(header.getUint32(8, true));
            return kind === streamItem ? { kind, value: this.#receive(this.#read(resultAt, width), ByteValues.native(this.#module, outputHandle, descriptor), decode) } : { kind, status: eventStatus, details };
        }));
    }

    // Waits until native code signals what the kind names. Cancelling ends the wait at once and leaves no observer behind.
    #watchStream(ticket, kind, signaled = () => {}) {
        let resolve;
        const ready = new Promise((settle) => {
            resolve = settle;
        });
        const key = this.#allocateKey();
        const cancel = () => {
            this.#observers.delete(key);
            resolve();
        };
        this.#observers.set(key, () => {
            cancel();
            signaled();
        });

        try {
            this.#withWords(tokenWidth, (address) => {
                this.#write(address, ticket);
                check(this.#module._polyglue_wasm_stream_watch(address, key, kind));
            });
        } catch (error) {
            this.#observers.delete(key);
            throw error;
        }

        return { ready, cancel };
    }

    // Marks a token JavaScript keeps as held by its attachment, so every later use fails once JavaScript closes. DataRef owners name bytes and never reach an implementation, so no attachment holds them.
    #hold(token) {
        const entry = this.#find(token);
        const status = entry.releasePoint === dataRelease ? 0 : this.#module._polyglue_wasm_hold(...entry.words);

        if (status !== 0) {
            token.release();
            throw new PolyGlueError(statusOf(status));
        }

        return token;
    }

    // Marks a stream ticket as held by the attachment of JavaScript, or releases it when JavaScript is closing.
    #holdStream(words) {
        const status = this.#module._polyglue_wasm_hold(...words);

        if (status !== 0) {
            this.#module._polyglue_wasm_stream_release(...words);
            throw new PolyGlueError(statusOf(status));
        }
    }

    // Closes the attachment of JavaScript. Every reference it holds ends with it, and the next use opens a new attachment.
    close() {
        check(this.#module._polyglue_wasm_close());
    }

    #releaseTicket(source) {
        if (!source.released) {
            source.released = true;
            this.#module._polyglue_wasm_stream_release(...source.words);
        }
    }

    // Asks native code whether the provider behind a token advertises another contract. Only an incompatible contract answers no, and every other failure is an error.
    supports(entryPoint, token) {
        const words = this.#find(token).words;

        return this.#withWords(tokenWidth, (address) => {
            this.#write(address, words);
            const status = this.#module[entryPoint](address);

            if (status === codeOf(PolyGlueStatus.IncompatibleContract)) {
                return false;
            }

            check(status);
            return true;
        });
    }

    // The owner words of a live token, which native code borrows for the duration of one call.
    words(token) {
        return this.#find(token).words.slice();
    }

    changeService(entryPoint) {
        check(this.#module[entryPoint]());
    }

    containsService(entryPoint) {
        return this.#withWords(1, (output) => {
            this.#module.HEAPU8[output] = 0;
            check(this.#module[entryPoint](output));
            return this.#module.HEAPU8[output] !== 0;
        });
    }

    // The listener runs in a microtask after each change, never inside the call that changed the service.
    observeService(entryPoint, listener) {
        if (typeof listener !== "function") {
            throw new TypeError("The listener must be a function");
        }

        const key = this.#allocateKey();
        this.#observers.set(key, listener);

        try {
            const words = this.#withWords(tokenWidth, (output) => {
                this.#write(output, new BigUint64Array(tokenWidth));
                check(this.#module[entryPoint](key, output));
                return this.#read(output, tokenWidth);
            });
            let open = true;
            return Object.freeze({
                close: () => {
                    if (!open) {
                        return;
                    }

                    open = false;
                    this.#observers.delete(key);
                    check(this.#module._polyglue_wasm_service_observation_close(...words));
                },
            });
        } catch (error) {
            this.#observers.delete(key);
            throw error;
        }
    }

    invoke(owner, entryPoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode) {
        return this.#call(this.#find(owner).words, entryPoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode);
    }

    // A static operation has no receiver, so its entry point takes no owner words.
    callStatic(entryPoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode) {
        return this.#call(null, entryPoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode);
    }

    // Starts an async operation on a native implementation, or a static one when the owner is null. The promise settles after native code signals the terminal operation, and the providers the call lent stay bound until then.
    invokeAsync(owner, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode, lent) {
        return this.invokeCancellable(owner, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode, lent).promise;
    }

    // Starts an async operation and returns its promise with a cancel function. Cancelling asks the operation to stop, and the promise still settles once, with a cancelled failure when the cancellation wins.
    invokeCancellable(owner, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode, lent) {
        const started = { pending: 0 };
        let pending;

        try {
            pending = this.#startAsync(owner === null ? null : this.#find(owner).words, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode, started);
        } catch (error) {
            pending = Promise.reject(error);
        }

        const promise = pending.finally(() => {
            for (const provider of lent) {
                provider.release();
            }
        });
        const cancel = () => {
            if (started.pending !== 0) {
                check(this.#module._polyglue_wasm_async_cancel(started.pending));
            }
        };
        return Object.freeze({ promise, cancel });
    }

    // Runs an async operation of a JavaScript implementation and settles the native completion exactly once with the result or the failure. The start decodes the arguments, so one that cannot be decoded fails the operation like any other failure. The words of the completion are written before the work starts, so settling a failure needs no memory.
    serve(tokens, finishPoint, outputWidth, outputValues, start, encode, lent = []) {
        const address = this.#module._malloc(2 * tokenWidth * wordBytes) >>> 0;

        if (address === 0) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        this.#write(address, tokens);
        let work;

        try {
            work = this.#cancelled(tokens) ? Promise.reject(new PolyGlueError(PolyGlueStatus.Cancelled)) : Promise.resolve(start());
        } catch (error) {
            work = Promise.reject(error);
        }

        work.then((value) => this.#complete(address, finishPoint, outputWidth, outputValues, (output, values) => encode(value, output, values)))
            .catch((error) => this.#fail(address, finishPoint, error))
            .finally(() => {
                this.#module._free(address);

                for (const held of lent) {
                    held.release();
                }
            });
    }

    #startAsync(owner, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode, started) {
        const key = this.#allocateKey();
        const pending = this.#module._malloc(tokenWidth * wordBytes) >>> 0;

        if (pending === 0) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        return new Promise((resolve, reject) => {
            this.#operations.set(key, () => {
                // The operation is taken now, so a later cancel has nothing to stop.
                started.pending = 0;

                try {
                    resolve(this.#takeAsync(pending, takePoint, outputWidth, outputValues, decode));
                } catch (error) {
                    reject(error);
                }
            });

            try {
                const ownerWidth = owner === null ? 0 : tokenWidth;
                // A static operation without arguments still allocates one word, because an allocation of zero bytes may return no address.
                const width = Math.max(ownerWidth + inputWidth + (inputValues ? 1 : 0), 1);
                this.#withWords(width, (address) => this.#withValues(inputValues ? inputWidth : 0, (inputHandle) => {
                    const argumentsAt = address + ownerWidth * wordBytes;
                    const descriptor = inputValues ? argumentsAt + inputWidth * wordBytes : 0;
                    const words = new BigUint64Array(inputWidth);
                    encode(words, ByteValues.native(this.#module, inputHandle, descriptor));

                    if (owner !== null) {
                        this.#write(address, owner);
                    }

                    this.#write(argumentsAt, words);
                    this.#write(pending, new BigUint64Array(tokenWidth));
                    check(owner === null ? this.#module[startPoint](argumentsAt, inputHandle, pending, key) : this.#module[startPoint](address, argumentsAt, inputHandle, pending, key));
                    started.pending = pending;
                }));
            } catch (error) {
                this.#operations.delete(key);
                this.#module._free(pending);
                reject(error);
            }
        });
    }

    #takeAsync(pending, takePoint, outputWidth, outputValues, decode) {
        try {
            const width = Math.max(outputWidth, 1) + (outputValues ? 1 : 0) + 1;
            return this.#withWords(width, (resultAt) => this.#withValues(outputValues ? outputWidth : 0, (outputHandle) => {
                const descriptor = outputValues ? resultAt + outputWidth * wordBytes : 0;
                const detailsAt = resultAt + (width - 1) * wordBytes;
                this.#write(detailsAt, new BigUint64Array(1));
                const status = this.#module[takePoint](pending, resultAt, outputHandle, detailsAt);

                if (status !== 0) {
                    throw new PolyGlueError(statusOf(status), this.#adoptDetails(new Uint32Array(this.#module.HEAPU8.buffer, detailsAt, 1)[0]));
                }

                return this.#receive(this.#read(resultAt, outputWidth), ByteValues.native(this.#module, outputHandle, descriptor), decode);
            }));
        } finally {
            const status = this.#module._polyglue_wasm_async_release(pending);
            this.#module._free(pending);
            check(status);
        }
    }

    #settle(key) {
        const take = this.#operations.get(key);

        if (take === undefined) {
            return;
        }

        this.#operations.delete(key);
        queueMicrotask(take);
    }

    #cancelled(tokens) {
        return this.#withWords(tokenWidth + 1, (address) => {
            const output = address + tokenWidth * wordBytes;
            this.#write(address, tokens.subarray(tokenWidth, 2 * tokenWidth));
            this.#module.HEAPU8[output] = 0;
            check(this.#module._polyglue_wasm_execution_cancelled(address, output));
            return this.#module.HEAPU8[output] !== 0;
        });
    }

    // Completes an operation of a JavaScript implementation with the value its promise resolved with. A value that cannot be encoded throws before the operation completes, and its caller fails the operation.
    #complete(tokensAt, finishPoint, outputWidth, outputValues, encode) {
        this.#withWords(Math.max(outputWidth, 1) + (outputValues ? 1 : 0), (resultAt) => this.#withValues(outputValues ? outputWidth : 0, (outputHandle) => {
            const descriptor = outputValues ? resultAt + outputWidth * wordBytes : 0;

            this.#transferring(() => {
                const words = new BigUint64Array(outputWidth);

                try {
                    encode(words, ByteValues.native(this.#module, outputHandle, descriptor));
                } catch (error) {
                    throw encodingFailure(error);
                }

                this.#write(resultAt, words);
            });
            this.#module[finishPoint](tokensAt, 0, resultAt, outputHandle, 0);
        }));
    }

    // Fails an operation of a JavaScript implementation, whose caller receives the status and the message.
    #fail(tokensAt, finishPoint, error) {
        const status = failureCode(error);
        this.#withFailure(status, error, (details) => this.#module[finishPoint](tokensAt, status, 0, 0, details));
    }

    #call(owner, entryPoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode) {
        const usesValues = inputValues || outputValues;
        const ownerWidth = owner === null ? 0 : tokenWidth;
        const width = ownerWidth + inputWidth + outputWidth + (usesValues ? 1 : 0) + 1;

        return this.#withWords(width, (address) => this.#withValues(inputValues ? inputWidth : 0, (inputHandle) => this.#withValues(outputValues ? outputWidth : 0, (outputHandle) => {
            const argumentsAt = address + ownerWidth * wordBytes;
            const resultAt = argumentsAt + inputWidth * wordBytes;
            const descriptor = usesValues ? resultAt + outputWidth * wordBytes : 0;
            const detailsAt = address + (width - 1) * wordBytes;
            const words = new BigUint64Array(inputWidth);
            encode(words, ByteValues.native(this.#module, inputHandle, descriptor));
            this.#write(argumentsAt, words);
            this.#write(detailsAt, new BigUint64Array(1));

            if (owner !== null) {
                this.#write(address, owner);
            }

            const status = owner === null ? this.#module[entryPoint](argumentsAt, resultAt, inputHandle, outputHandle, detailsAt) : this.#module[entryPoint](address, argumentsAt, resultAt, inputHandle, outputHandle, detailsAt);

            if (status !== 0) {
                throw new PolyGlueError(statusOf(status), this.#adoptDetails(new Uint32Array(this.#module.HEAPU8.buffer, detailsAt, 1)[0]));
            }

            return this.#receive(this.#read(resultAt, outputWidth), ByteValues.native(this.#module, outputHandle, descriptor), decode);
        })));
    }

    #allocateKey() {
        const key = this.#nextKey;

        if (key > 0xffffffff) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        this.#nextKey += 1;
        return key;
    }

    #signal(key) {
        const listener = this.#observers.get(key);

        if (listener === undefined) {
            return;
        }

        queueMicrotask(() => {
            if (this.#observers.get(key) === listener) {
                listener();
            }
        });
    }

    #withValues(width, use) {
        if (width === 0) {
            return use(0);
        }

        const handle = this.#module._polyglue_wasm_values_create(width) >>> 0;

        if (handle === 0) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        try {
            return use(handle);
        } finally {
            this.#module._polyglue_wasm_values_release(handle);
        }
    }

    #remember(address) {
        return this.#token(this.#read(address, tokenWidth));
    }

    #token(words, borrowed = false, releasePoint = providerRelease, key = 0) {
        if (words.length !== tokenWidth || words[3] === 0n) {
            throw new PolyGlueError(PolyGlueStatus.InternalError);
        }

        const token = Object.freeze({ release: () => this.#release(token) });
        const entry = { words, releasing: false, borrowed, releasePoint, key };
        attachmentsByToken.set(token, this);
        this.#tokens.set(token, entry);

        // A borrowed owner belongs to native code, which ends it, so only an owning token is released by the garbage collector.
        if (!borrowed) {
            this.#owners.register(token, entry, token);
        }

        return token;
    }

    #find(token) {
        const attachment = attachmentsByToken.get(token);

        if (attachment !== undefined && attachment !== this) {
            throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
        }

        const entry = this.#tokens.get(token);

        if (entry === undefined || entry.releasing) {
            throw new PolyGlueError(PolyGlueStatus.StaleHandle);
        }

        return entry;
    }

    // Releases a token once. A second release changes nothing, and a later call through the token fails as a stale handle.
    #release(token) {
        const entry = this.#tokens.get(token);

        if (entry === undefined || entry.releasing) {
            return;
        }

        // A borrowed owner belongs to native code, so releasing it only ends the borrow.
        if (entry.borrowed) {
            this.#tokens.delete(token);
            return;
        }

        entry.releasing = true;

        try {
            const status = this.#module[entry.releasePoint](...entry.words);
            check(status);
            this.#tokens.delete(token);
            this.#owners.unregister(token);
        } finally {
            entry.releasing = false;
        }
    }

    // Reads and releases the details a failed call published, so the JavaScript error carries the operation, phase and safe message.
    #adoptDetails(details) {
        if (details === 0) {
            return null;
        }

        try {
            const text = (part) => {
                const size = this.#module._polyglue_wasm_error_details_size(details, part) >>> 0;
                const data = this.#module._polyglue_wasm_error_details_data(details, part) >>> 0;
                return size === 0 ? "" : detailsDecoder.decode(this.#module.HEAPU8.slice(data, data + size));
            };

            return Object.freeze({ operation: text(0), phase: text(1), message: text(2) });
        } finally {
            this.#module._polyglue_wasm_error_details_destroy(details);
        }
    }

    // Publishes what a JavaScript implementation reported for its failure. Native code names the operation, and a nested failure keeps its own phase.
    #reportFailure(details, status, error) {
        if (details === 0) {
            return;
        }

        const known = error instanceof PolyGlueError ? error.details : null;
        const phase = detailsEncoder.encode(known?.phase || "provider");
        const message = detailsEncoder.encode(known?.message || failureMessage(error));
        const size = phase.length + message.length;
        const buffer = this.#module._malloc(Math.max(size, 1)) >>> 0;

        if (buffer === 0) {
            return;
        }

        try {
            this.#module.HEAPU8.set(phase, buffer);
            this.#module.HEAPU8.set(message, buffer + phase.length);
            this.#module._polyglue_wasm_error_details_report(details, status, buffer, phase.length, buffer + phase.length, message.length);
        } finally {
            this.#module._free(buffer);
        }
    }

    // Creates the implementation the IDL names for a service, the first time a call reaches its empty slot. The generated module of the interface declares the creator when the app imports it, and the creator sets the service.
    #create(language, identity, identitySize, implementation, implementationSize, details) {
        const service = detailsDecoder.decode(this.#module.HEAPU8.subarray(identity, identity + identitySize));
        const name = detailsDecoder.decode(this.#module.HEAPU8.subarray(implementation, implementation + implementationSize));
        const creator = globalThis[creatorsKey]?.get(service);

        if (creator === undefined) {
            const status = codeOf(PolyGlueStatus.NotReady);
            this.#reportFailure(details, status, new PolyGlueError(PolyGlueStatus.NotReady, { operation: "", phase: "create", message: unready(language, service, name) }));
            return status;
        }

        try {
            creator();
            return 0;
        } catch (error) {
            const status = error instanceof PolyGlueError ? failureCode(error) : providerFailed;
            const reported = error instanceof PolyGlueError ? error : new Error(`Creating ${name} for ${service} failed: ${failureMessage(error)}`);
            this.#reportFailure(details, status, reported);
            return status;
        }
    }

    #dispatch(key, operation, input, width, inputHandle, output, resultWidth, outputHandle, details) {
        const dispatch = this.#providers.get(key);

        if (dispatch === undefined) {
            return codeOf(PolyGlueStatus.StaleHandle);
        }

        const call = (descriptor) => this.#transferring(() => {
            const result = dispatch(operation, this.#read(input, width), ByteValues.native(this.#module, inputHandle, descriptor), ByteValues.native(this.#module, outputHandle, descriptor));

            if (result.length !== resultWidth) {
                throw new PolyGlueError(PolyGlueStatus.InvalidArgument);
            }

            this.#write(output, result);
            return 0;
        });

        const scope = [];
        this.#scopes.push(scope);

        try {
            return inputHandle !== 0 || outputHandle !== 0 ? this.#withWords(1, call) : call(0);
        } catch (error) {
            const reported = error instanceof PolyGlueError ? codeOf(error.status) : providerFailed;
            // A JavaScript adapter that rejects a value of the call fails it as a conversion.
            const status = Number.isInteger(reported) && ((reported > 0 && reported <= providerFailed) || reported === conversionFailed) ? reported : providerFailed;
            this.#reportFailure(details, status, error);
            return status;
        } finally {
            this.#scopes.pop();

            // A scoped callback that native code lent for this dispatch stops working when the dispatch returns.
            for (const token of scope) {
                token.release();
            }
        }
    }

    // Scratch bytes for one native call. An empty range still gets a valid address, so native code never sees a null pointer for data it must not read.
    #withBytes(size, use) {
        const address = this.#module._malloc(size === 0 ? 1 : size) >>> 0;

        if (address === 0) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        try {
            return use(address);
        } finally {
            this.#module._free(address);
        }
    }

    #withWords(width, use) {
        const address = this.#module._malloc(width * wordBytes) >>> 0;

        if (address === 0) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        try {
            return use(address);
        } finally {
            this.#module._free(address);
        }
    }

    #view(address, width) {
        const heap = this.#module.HEAPU8;
        const bytes = width * wordBytes;

        if (address === 0 || address % wordBytes !== 0 || bytes > heap.byteLength - address) {
            throw new PolyGlueError(PolyGlueStatus.InvalidArgument);
        }

        return new DataView(heap.buffer, heap.byteOffset + address, bytes);
    }

    #read(address, width) {
        if (width === 0) {
            return new BigUint64Array();
        }

        const view = this.#view(address, width);
        const words = new BigUint64Array(width);

        for (let index = 0; index < width; index += 1) {
            words[index] = view.getBigUint64(index * wordBytes, true);
        }

        return words;
    }

    #write(address, words) {
        if (words.length === 0) {
            return;
        }

        const view = this.#view(address, words.length);

        for (let index = 0; index < words.length; index += 1) {
            view.setBigUint64(index * wordBytes, words[index], true);
        }
    }
}
