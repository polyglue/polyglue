import { ByteValues } from "./byte-values.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus, codeOf, statusOf } from "./polyglue-status.mjs";

const abiVersion = 3;
const tokenWidth = 4;
const wordBytes = 8;
const providerFailed = codeOf(PolyGlueStatus.ProviderFailed);
const attachments = new WeakSet();
const attachmentsByToken = new WeakMap();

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
    #nextKey = 1;

    static async load(factory, options, contract) {
        const bridge = new WasmBridge();
        const module = await factory({
            ...options,
            polyglueDispatch: (key, operation, input, width, inputHandle, output, resultWidth, outputHandle) => bridge.#dispatch(key, operation, input, width, inputHandle, output, resultWidth, outputHandle),
            polyglueDrop: (key) => bridge.#providers.delete(key),
            polyglueSignal: (key) => bridge.#signal(key),
        });

        if (module?._polyglue_wasm_abi?.() !== abiVersion || !(module.HEAPU8 instanceof Uint8Array)) {
            throw new PolyGlueError(PolyGlueStatus.IncompatibleAbi);
        }

        if (module._polyglue_wasm_check_contract?.(...contract) !== 0) {
            throw new PolyGlueError(PolyGlueStatus.IncompatibleContract);
        }

        if (attachments.has(module)) {
            throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
        }

        attachments.add(module);
        bridge.#module = module;
        return bridge;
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

    #token(words) {
        if (words.length !== tokenWidth || words[3] === 0n) {
            throw new PolyGlueError(PolyGlueStatus.InternalError);
        }

        const token = { close: () => this.#close(token) };
        attachmentsByToken.set(token, this);
        this.#tokens.set(token, { words, closing: false });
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

        try {
            return inputHandle !== 0 || outputHandle !== 0 ? this.#withWords(1, call) : call(0);
        } catch (error) {
            const status = error instanceof PolyGlueError ? codeOf(error.status) : providerFailed;
            return Number.isInteger(status) && status > 0 && status <= providerFailed ? status : providerFailed;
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
