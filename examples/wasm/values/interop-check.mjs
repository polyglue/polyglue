function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function rejects(expected, action) {
    try {
        action();
    } catch (error) {
        check(error.status === expected, `Expected status ${expected}, received ${error}`);
        return;
    }

    throw new Error(`Expected status ${expected}`);
}

export async function verifyInterop(createModule, api) {
    let wasm;
    const { services } = await api.loadBindings(async (options) => {
        wasm = await createModule(options);
        return wasm;
    });
    check(wasm._polyglue_fixture_set_service() === 0, "C++ sets its store");
    const native = services.get(api.Store);
    const text = "\uFEFF\uFEFFe\u0301\0\u{1f4a1}";
    const bytes = new Uint8Array([0xff, 0, 0x80]);
    let managed;

    try {
        const packet = new api.Packet(bytes, new api.Header(text, true));
        bytes[0] = 0;
        packet.payload[0] = 0;
        const returned = native.echo(packet);
        check(returned.header.text === text && returned.header.active, "Nested UTF-8 text round trips exactly");
        check(returned.payload.join(",") === "255,0,128", "Records snapshotted caller-owned bytes");
        check(native.text(text) === text && native.length(text) === 14n, "UTF-8 byte length preserves BOM, NUL and supplementary characters");
        check(native.text("") === "" && native.binary(new Uint8Array()).length === 0, "Empty values remain present");
        const direct = native.binary(packet.payload);
        direct[0] = 0;
        check(packet.payload[0] === 255 && returned.payload[0] === 255, "Binary results are independent");

        rejects("invalidArgument", () => native.text("\ud800"));
        rejects("invalidArgument", () => native.binary(new Int8Array(1)));
        const detached = new Uint8Array(1);
        structuredClone(detached.buffer, { transfer: [detached.buffer] });
        rejects("invalidArgument", () => native.binary(detached));
        const resizable = new ArrayBuffer(4, { maxByteLength: 8 });
        const view = new Uint8Array(resizable, 2, 2);
        resizable.resize(1);
        rejects("invalidArgument", () => native.binary(view));
        if (typeof SharedArrayBuffer !== "undefined") {
            rejects("invalidArgument", () => native.binary(new Uint8Array(new SharedArrayBuffer(1))));
        }
        rejects("invalidDescriptor", () => native.text("bad result"));

        {
            const owner = wasm._malloc(32) >>> 0;
            const scratch = wasm._malloc(24) >>> 0;
            const input = wasm._polyglue_wasm_values_create(1) >>> 0;
            const output = wasm._polyglue_wasm_values_create(1) >>> 0;
            const call = () => wasm._polyglue_wasm_invoke_polyglue_messages_call_store_text(owner, scratch, scratch + 8, input, output);

            try {
                check(wasm._polyglue_wasm_service_get_polyglue_messages_interface_store(owner) === 0, "The store slot must give a native owner");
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
                check(reserve !== 0, "The fixture forced a memory growth");
                wasm._free(reserve);
                grew = wasm.HEAPU8.buffer !== before;
                return new api.Packet(input.payload, new api.Header(input.header.text, input.header.active));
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

        check(wasm._polyglue_fixture_verify_service() === 0, "C++ invokes the JS provider with direct and nested values");
        check(grew, "A provider call survives WebAssembly memory growth");
        managed = services.get(api.Store);
        rejects("invalidDescriptor", () => managed.text("invalid JS result"));
    } finally {
        managed?.close();
        native.close();
        services.clear(api.Store);
    }
}
