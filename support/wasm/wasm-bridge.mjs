import { ByteValues } from "./byte-values.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus, codeOf, statusOf } from "./polyglue-status.mjs";

const abiVersion = 4;
const tokenWidth = 4;
const wordBytes = 8;
const providerFailed = codeOf(PolyGlueStatus.ProviderFailed);
const statusLast = codeOf(PolyGlueStatus.DeadlineExceeded);
const notTerminal = new Set([codeOf(PolyGlueStatus.DrainPending), codeOf(PolyGlueStatus.NotReady)]);
const attachments = new WeakSet();
const attachmentsByToken = new WeakMap();

// The status a failed JavaScript implementation reports: its own PolyGlue status when that is a terminal failure, cancelled for an abort, and provider failed otherwise.
function failureCode(error) {
    if (error instanceof PolyGlueError) {
        const code = codeOf(error.status);
        return code > 0 && code <= statusLast && !notTerminal.has(code) ? code : providerFailed;
    }

    return error?.name === "AbortError" ? codeOf(PolyGlueStatus.Cancelled) : providerFailed;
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
    #operations = new Map();
    #scopes = [];
    #callbacks = new FinalizationRegistry((token) => token.close());
    #nextKey = 1;

    static async load(factory, options, contract) {
        const bridge = new WasmBridge();
        const module = await factory({
            ...options,
            polyglueDispatch: (key, operation, input, width, inputHandle, output, resultWidth, outputHandle) => bridge.#dispatch(key, operation, input, width, inputHandle, output, resultWidth, outputHandle),
            polyglueDrop: (key) => bridge.#providers.delete(key),
            polyglueSignal: (key) => bridge.#signal(key),
            polyglueSettle: (key) => bridge.#settle(key),
        });

        if (module?._polyglue_wasm_abi?.() !== abiVersion || !(module.HEAPU8 instanceof Uint8Array)) {
            throw new PolyGlueError(PolyGlueStatus.IncompatibleAbi);
        }

        if (attachments.has(module)) {
            throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
        }

        bridge.#module = module;
        bridge.checkContract(contract);
        attachments.add(module);
        return bridge;
    }

    // Checks that the instance links the native glue a module's JavaScript was generated with.
    checkContract(contract) {
        if (this.#module[contract.entry]?.(...contract.words) !== 0) {
            throw new PolyGlueError(PolyGlueStatus.IncompatibleContract);
        }
    }

    setService(entryPoint, dispatch) {
        const key = this.#allocateKey();
        this.#providers.set(key, dispatch);
        const status = this.#module[entryPoint](key);

        if (status !== 0) {
            this.#providers.delete(key);
            throw new PolyGlueError(statusOf(status));
        }
    }

    getService(entryPoint) {
        return this.#withWords(tokenWidth, (output) => {
            this.#write(output, new BigUint64Array(tokenWidth));
            check(this.#module[entryPoint](output));
            return this.#remember(output);
        });
    }

    // Binds a JavaScript implementation as a provider for one call. The caller closes the returned owner when the call ends, and native code keeps the provider alive only while it holds its own reference.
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

            return this.#remember(output);
        });
    }

    // Retains an owner that native code lends to a JavaScript implementation for one call, so the implementation may keep it until it closes it.
    retain(words) {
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

    // A retained native callback keeps its owner until close or until the function is garbage collected.
    keep(callable, token) {
        this.#callbacks.register(callable, token, token);
        Object.defineProperty(callable, "close", {
            value: () => {
                this.#callbacks.unregister(token);
                token.close();
            },
        });
        return callable;
    }

    // A one-shot native callback releases its owner after its only call, so a second call fails as a stale handle.
    once(callable, token) {
        const single = (...values) => {
            this.#callbacks.unregister(token);

            try {
                return callable(...values);
            } finally {
                token.close();
            }
        };

        this.#callbacks.register(single, token, token);
        return single;
    }

    // Hands the owner of a token to native code, which releases it after delivering a result, so the token no longer owns it.
    transfer(token) {
        const entry = this.#find(token);
        this.#tokens.delete(token);
        return entry.words.slice();
    }

    // Takes over an owner that a native call returned in its result words.
    adopt(words) {
        return this.#token(words.slice(0, tokenWidth));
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

    // Starts an async operation on a native implementation. The promise settles after native code signals the terminal operation, and the providers the call lent stay bound until then.
    invokeAsync(owner, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode, lent) {
        let pending;

        try {
            pending = this.#startAsync(this.#find(owner).words, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode);
        } catch (error) {
            pending = Promise.reject(error);
        }

        return pending.finally(() => {
            for (const provider of lent) {
                provider.close();
            }
        });
    }

    // Runs an async operation of a JavaScript implementation. The dispatch already decoded the arguments, and this settles the native completion exactly once with the result or the failure.
    serve(tokens, finishPoint, outputWidth, outputValues, start, encode) {
        let work;

        try {
            work = this.#cancelled(tokens) ? Promise.reject(new PolyGlueError(PolyGlueStatus.Cancelled)) : Promise.resolve(start());
        } catch (error) {
            work = Promise.reject(error);
        }

        work.then(
            (value) => this.#finish(tokens, finishPoint, 0, outputWidth, outputValues, (output, values) => encode(value, output, values)),
            (error) => this.#finish(tokens, finishPoint, failureCode(error), 0, false, null),
        );
    }

    #startAsync(owner, startPoint, takePoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode) {
        const key = this.#allocateKey();
        const pending = this.#module._malloc(tokenWidth * wordBytes) >>> 0;

        if (pending === 0) {
            throw new PolyGlueError(PolyGlueStatus.ResourceExhausted);
        }

        return new Promise((resolve, reject) => {
            this.#operations.set(key, () => {
                try {
                    resolve(this.#takeAsync(pending, takePoint, outputWidth, outputValues, decode));
                } catch (error) {
                    reject(error);
                }
            });

            try {
                const width = tokenWidth + inputWidth + (inputValues ? 1 : 0);
                this.#withWords(width, (address) => this.#withValues(inputValues ? inputWidth : 0, (inputHandle) => {
                    const argumentsAt = address + tokenWidth * wordBytes;
                    const descriptor = inputValues ? argumentsAt + inputWidth * wordBytes : 0;
                    const words = new BigUint64Array(inputWidth);
                    encode(words, ByteValues.native(this.#module, inputHandle, descriptor));
                    this.#write(address, owner);
                    this.#write(argumentsAt, words);
                    this.#write(pending, new BigUint64Array(tokenWidth));
                    check(this.#module[startPoint](address, argumentsAt, inputHandle, pending, key));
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
            const width = Math.max(outputWidth, 1) + (outputValues ? 1 : 0);
            return this.#withWords(width, (resultAt) => this.#withValues(outputValues ? outputWidth : 0, (outputHandle) => {
                const descriptor = outputValues ? resultAt + outputWidth * wordBytes : 0;
                check(this.#module[takePoint](pending, resultAt, outputHandle));
                return decode(this.#read(resultAt, outputWidth), ByteValues.native(this.#module, outputHandle, descriptor));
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

    #finish(tokens, finishPoint, failed, outputWidth, outputValues, encode) {
        const width = 2 * tokenWidth + Math.max(outputWidth, 1) + (outputValues ? 1 : 0);

        this.#withWords(width, (address) => this.#withValues(outputValues ? outputWidth : 0, (outputHandle) => {
            const resultAt = address + 2 * tokenWidth * wordBytes;
            const descriptor = outputValues ? resultAt + outputWidth * wordBytes : 0;
            let status = failed;
            this.#write(address, tokens);

            if (status === 0) {
                try {
                    const words = new BigUint64Array(outputWidth);
                    encode(words, ByteValues.native(this.#module, outputHandle, descriptor));
                    this.#write(resultAt, words);
                } catch (error) {
                    status = failureCode(error);
                }
            }

            this.#module[finishPoint](address, status, resultAt, status === 0 ? outputHandle : 0);
        }));
    }

    #call(owner, entryPoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode) {
        const usesValues = inputValues || outputValues;
        const ownerWidth = owner === null ? 0 : tokenWidth;
        const width = Math.max(ownerWidth + inputWidth + outputWidth + (usesValues ? 1 : 0), 1);

        return this.#withWords(width, (address) => this.#withValues(inputValues ? inputWidth : 0, (inputHandle) => this.#withValues(outputValues ? outputWidth : 0, (outputHandle) => {
            const argumentsAt = address + ownerWidth * wordBytes;
            const resultAt = argumentsAt + inputWidth * wordBytes;
            const descriptor = usesValues ? resultAt + outputWidth * wordBytes : 0;
            const words = new BigUint64Array(inputWidth);
            encode(words, ByteValues.native(this.#module, inputHandle, descriptor));
            this.#write(argumentsAt, words);

            if (owner === null) {
                check(this.#module[entryPoint](argumentsAt, resultAt, inputHandle, outputHandle));
            } else {
                this.#write(address, owner);
                check(this.#module[entryPoint](address, argumentsAt, resultAt, inputHandle, outputHandle));
            }

            return decode(this.#read(resultAt, outputWidth), ByteValues.native(this.#module, outputHandle, descriptor));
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

    #token(words, borrowed = false) {
        if (words.length !== tokenWidth || words[3] === 0n) {
            throw new PolyGlueError(PolyGlueStatus.InternalError);
        }

        const token = { close: () => this.#close(token) };
        attachmentsByToken.set(token, this);
        this.#tokens.set(token, { words, closing: false, borrowed });
        return Object.freeze(token);
    }

    #find(token) {
        const attachment = attachmentsByToken.get(token);

        if (attachment !== undefined && attachment !== this) {
            throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
        }

        const entry = this.#tokens.get(token);

        if (entry === undefined || entry.closing) {
            throw new PolyGlueError(PolyGlueStatus.StaleHandle);
        }

        return entry;
    }

    #close(token) {
        const entry = this.#tokens.get(token);

        if (entry === undefined || entry.closing) {
            return;
        }

        // A borrowed owner belongs to native code, so closing it only ends the borrow.
        if (entry.borrowed) {
            this.#tokens.delete(token);
            return;
        }

        entry.closing = true;

        try {
            const status = this.#module._polyglue_wasm_provider_release(...entry.words);
            check(status);
            this.#tokens.delete(token);
        } finally {
            entry.closing = false;
        }
    }

    #dispatch(key, operation, input, width, inputHandle, output, resultWidth, outputHandle) {
        const dispatch = this.#providers.get(key);

        if (dispatch === undefined) {
            return codeOf(PolyGlueStatus.StaleHandle);
        }

        const call = (descriptor) => {
            const result = dispatch(operation, this.#read(input, width), ByteValues.native(this.#module, inputHandle, descriptor), ByteValues.native(this.#module, outputHandle, descriptor));

            if (result.length !== resultWidth) {
                return codeOf(PolyGlueStatus.InvalidArgument);
            }

            this.#write(output, result);
            return 0;
        };

        const scope = [];
        this.#scopes.push(scope);

        try {
            return inputHandle !== 0 || outputHandle !== 0 ? this.#withWords(1, call) : call(0);
        } catch (error) {
            const status = error instanceof PolyGlueError ? codeOf(error.status) : providerFailed;
            return Number.isInteger(status) && status > 0 && status <= providerFailed ? status : providerFailed;
        } finally {
            this.#scopes.pop();

            // A scoped callback that native code lent for this dispatch stops working when the dispatch returns.
            for (const token of scope) {
                token.close();
            }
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
