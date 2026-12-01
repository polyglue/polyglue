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

    openContext() {
        return this.#withWords(tokenWidth, (output) => {
            check(this.#module._polyglue_wasm_context_open(output));
            return this.#remember(output, "context");
        });
    }

    bind(context, binding, dispatch) {
        const key = this.#allocateKey();
        this.#providers.set(key, dispatch);

        try {
            return this.bindNative(context, (control, owner) => this.#module[binding](control, key, owner));
        } catch (error) {
            this.#providers.delete(key);
            throw error;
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
            return this.#remember(output, "provider");
        });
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

    bindNative(context, bind) {
        return this.#acquire(context, "context", bind);
    }

    retain(owner, entryPoint) {
        return this.#acquire(owner, "provider", (input, output) => this.#module[entryPoint](input, output));
    }

    invoke(owner, entryPoint, inputWidth, outputWidth, inputValues, outputValues, encode, decode) {
        const token = this.#find(owner, "provider");
        const usesValues = inputValues || outputValues;
        const width = tokenWidth + inputWidth + outputWidth + (usesValues ? 1 : 0);

        return this.#withWords(width, (address) => this.#withValues(inputValues ? inputWidth : 0, (inputHandle) => this.#withValues(outputValues ? outputWidth : 0, (outputHandle) => {
            const argumentsAt = address + tokenWidth * wordBytes;
            const resultAt = argumentsAt + inputWidth * wordBytes;
            const descriptor = usesValues ? resultAt + outputWidth * wordBytes : 0;
            const words = new BigUint64Array(inputWidth);
            encode(words, new ByteValues(this.#module, inputHandle, descriptor));
            this.#write(address, token.words);
            this.#write(argumentsAt, words);
            check(this.#module[entryPoint](address, argumentsAt, resultAt, inputHandle, outputHandle));
            return decode(this.#read(resultAt, outputWidth), new ByteValues(this.#module, outputHandle, descriptor));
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

    #acquire(token, kind, acquire) {
        const entry = this.#find(token, kind);
        return this.#withWords(2 * tokenWidth, (input) => {
            const output = input + tokenWidth * wordBytes;
            this.#write(input, entry.words);
            this.#write(output, new BigUint64Array(tokenWidth));
            check(acquire(input, output));
            return this.#remember(output, "provider");
        });
    }

    #remember(address, kind) {
        const words = this.#read(address, tokenWidth);

        if (words[3] === 0n) {
            throw new PolyGlueError(PolyGlueStatus.InternalError);
        }

        const token = { close: () => this.#close(token, kind) };

        if (kind === "provider") {
            token.withNativeOwner = (action) => this.#withOwner(token, action);
        }

        attachmentsByToken.set(token, this);
        this.#tokens.set(token, { kind, words, closing: false });
        return Object.freeze(token);
    }

    #withOwner(token, action) {
        const entry = this.#find(token, "provider");
        return this.#withWords(tokenWidth, (address) => {
            this.#write(address, entry.words);
            const result = action(address);

            if (result != null && typeof result.then === "function") {
                throw new TypeError("Native owner access must finish synchronously");
            }

            return result;
        });
    }

    #find(token, kind) {
        const attachment = attachmentsByToken.get(token);

        if (attachment !== undefined && attachment !== this) {
            throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
        }

        const entry = this.#tokens.get(token);

        if (entry === undefined || entry.closing) {
            throw new PolyGlueError(PolyGlueStatus.StaleHandle);
        }

        if (entry.kind !== kind) {
            throw new PolyGlueError(PolyGlueStatus.WrongHandleKind);
        }

        return entry;
    }

    #close(token, kind) {
        const entry = this.#tokens.get(token);

        if (entry === undefined || entry.closing) {
            return;
        }

        entry.closing = true;

        try {
            const status = kind === "context" ? this.#module._polyglue_wasm_context_close(...entry.words) : this.#module._polyglue_wasm_provider_release(...entry.words);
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
            const result = dispatch(operation, this.#read(input, width), new ByteValues(this.#module, inputHandle, descriptor), new ByteValues(this.#module, outputHandle, descriptor));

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
