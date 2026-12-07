function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

// Feeds the generated text and bytes adapters raw words a typed caller can never produce, and grows WebAssembly memory during a provider call.
export async function verifyInterop(api, wasm) {
    const services = api.ServiceRegistry;
    api.StoreFixture.setService();

    try {
        {
            const owner = wasm._malloc(32) >>> 0;
            const scratch = wasm._malloc(24) >>> 0;
            const input = wasm._polyglue_wasm_values_create(1) >>> 0;
            const output = wasm._polyglue_wasm_values_create(1) >>> 0;
            const call = () => wasm._polyglue_wasm_invoke_messages_store_text(owner, scratch, scratch + 8, input, output);

            try {
                check(wasm._polyglue_wasm_service_get_messages_store(owner) === 0, "The store slot must give a native owner");
                check(call() === 1, "An empty byte holder cannot supply a declared text argument");
                check(wasm._polyglue_wasm_values_allocate(input, 0, 2, scratch + 16) === 0, "The fixture can prepare a raw UTF-8 argument");
                const address = new DataView(wasm.HEAPU8.buffer).getUint32(scratch + 16, true);
                wasm.HEAPU8.set([0xc0, 0x80], address);
                check(call() === 1, "Native validation rejects malformed UTF-8");
                check(wasm._polyglue_wasm_values_release(input) === 0 && call() === 1, "Consumed temporary handles cannot be reused");
                const words = [0, 8, 16, 24].map((offset) => new DataView(wasm.HEAPU8.buffer, owner, 32).getBigUint64(offset, true));
                check(wasm._polyglue_wasm_provider_release(...words) === 0, "The native owner must be released once");
            } finally {
                wasm._polyglue_wasm_values_release(input);
                wasm._polyglue_wasm_values_release(output);
                wasm._free(scratch);
                wasm._free(owner);
            }
        }

        let grew = false;
        services.set(api.Store, {
            echo(input) {
                const before = wasm.HEAPU8.buffer;
                const reserve = wasm._malloc(wasm.HEAPU8.length) >>> 0;
                check(reserve !== 0, "The check forced a memory growth");
                wasm._free(reserve);
                grew = wasm.HEAPU8.buffer !== before;
                return new api.Letter(input.payload, new api.Envelope(input.envelope.text, input.envelope.active));
            },
            text(input) {
                if (input === "provider error") {
                    throw new api.PolyGlueError(api.PolyGlueStatus.ProviderFailed);
                }

                return input === "invalid JS result" ? "\ud800" : input;
            },
            binary: (input) => input,
            length: (input) => BigInt(new TextEncoder().encode(input).length),
        });

        api.StoreFixture.verify();
        check(grew, "A provider call survives WebAssembly memory growth");
    } finally {
        services.clear(api.Store);
    }
}
