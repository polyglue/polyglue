import { PolyGlueError } from "./polyglue-error.mjs";

const abiVersion = 1;
const tokenWidth = 4;
const wordBytes = 8;
const invalidArgument = 1;
const invalidOrigin = 3;
const staleHandle = 4;
const wrongHandleKind = 5;
const incompatibleContract = 6;
const incompatibleAbi = 7;
const resourceExhausted = 10;
const internalError = 12;
const providerFailed = 13;
const attachments = new WeakSet();
const attachmentsByToken = new WeakMap();

function check(status) {
    if (status !== 0) {
        throw new PolyGlueError(status);
    }
}

export class WasmBridge {
    #module;
    #tokens = new WeakMap();
    #providers = new Map();
    #nextKey = 1;

    static async load(factory, options, contract) {
        const bridge = new WasmBridge();
        const module = await factory({
            ...options,
            polyglueDispatch: (key, operation, input, width, output, resultWidth) => bridge.#dispatch(key, operation, input, width, output, resultWidth),
            polyglueDrop: (key) => bridge.#providers.delete(key),
        });

        if (module?._pg_wasm_abi?.() !== abiVersion || !(module.HEAPU8 instanceof Uint8Array)) {
            throw new PolyGlueError(incompatibleAbi);
        }

        if (module._pg_wasm_check_contract?.(...contract) !== 0) {
            throw new PolyGlueError(incompatibleContract);
        }

        if (attachments.has(module)) {
            throw new PolyGlueError(invalidOrigin);
        }

        attachments.add(module);
        bridge.#module = module;
        return bridge;
    }

    openContext() {
        return this.#withWords(tokenWidth, (output) => {
            check(this.#module._pg_wasm_context_open(output));
            return this.#remember(output, "context");
        });
    }

    bind(context, binding, dispatch) {
        const key = this.#nextKey;

        if (key > 0xffffffff) {
            throw new PolyGlueError(resourceExhausted);
        }

        this.#nextKey += 1;
        this.#providers.set(key, dispatch);

        try {
            return this.bindNative(context, (control, owner) => this.#module[binding](control, key, owner));
        } catch (error) {
            this.#providers.delete(key);
            throw error;
        }
    }

    bindNative(context, bind) {
        return this.#acquire(context, "context", bind);
    }

    retain(owner, entryPoint) {
        return this.#acquire(owner, "provider", (input, output) => this.#module[entryPoint](input, output));
    }

    invoke(owner, entryPoint, input, outputWidth) {
        const token = this.#find(owner, "provider");
        return this.#withWords(tokenWidth + input.length + outputWidth, (address) => {
            const argumentsAt = address + tokenWidth * wordBytes;
            const resultAt = argumentsAt + input.length * wordBytes;
            this.#write(address, token.words);
            this.#write(argumentsAt, input);
            check(this.#module[entryPoint](address, argumentsAt, resultAt));
            return this.#read(resultAt, outputWidth);
        });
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
            throw new PolyGlueError(internalError);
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
            throw new PolyGlueError(invalidOrigin);
        }

        const entry = this.#tokens.get(token);

        if (entry === undefined || entry.closing) {
            throw new PolyGlueError(staleHandle);
        }

        if (entry.kind !== kind) {
            throw new PolyGlueError(wrongHandleKind);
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
            const status = kind === "context" ? this.#module._pg_wasm_context_close(...entry.words) : this.#module._pg_wasm_provider_release(...entry.words);
            check(status);
            this.#tokens.delete(token);
        } finally {
            entry.closing = false;
        }
    }

    #dispatch(key, operation, input, width, output, resultWidth) {
        const dispatch = this.#providers.get(key);

        if (dispatch === undefined) {
            return staleHandle;
        }

        try {
            const result = dispatch(operation, this.#read(input, width));

            if (result.length !== resultWidth) {
                return invalidArgument;
            }

            this.#write(output, result);
            return 0;
        } catch (error) {
            const status = error instanceof PolyGlueError ? error.status : providerFailed;
            return Number.isInteger(status) && status > 0 && status <= providerFailed ? status : providerFailed;
        }
    }

    #withWords(width, use) {
        const address = this.#module._malloc(width * wordBytes) >>> 0;

        if (address === 0) {
            throw new PolyGlueError(resourceExhausted);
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
            throw new PolyGlueError(invalidArgument);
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
