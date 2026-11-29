function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function rejects(action, predicate) {
    try {
        action();
    } catch (error) {
        check(predicate(error), `Unexpected error: ${error}`);
        return;
    }

    throw new Error("Expected a rejected value");
}

export async function verifyInterop(createModule, api) {
    let wasm;
    const bindings = await api.loadBindings(async (options) => {
        wasm = await createModule(options);
        return wasm;
    });
    const context = bindings.openContext();
    const nativeOwner = bindings.bindNative(context, wasm._pg_fixture_bind);
    const native = bindings.connectPreferences(nativeOwner);
    let managedOwner;

    try {
        const source = new Uint8Array([0, 255]);
        const input = new api.Selection("", { enabled: false, attachment: source });
        source.fill(7);
        const selection = native.select(input);
        check(selection.enabled === false && selection.label === "" && selection.attachment[1] === 255, "Fields preserve false, empty and copied values");
        selection.attachment.fill(9);
        check(selection.attachment[1] === 255, "Binary getter returns an independent copy");
        const defaults = native.select(new api.Selection(""));
        check(defaults.attachment === null, "Omitted nullable field without a default becomes null");
        check(defaults.enabled === false && defaults.biography === "New user\0💡", "Omitted nullable fields use their declared defaults");
        check(defaults.accountId === 18446744073709551615n && Object.is(defaults.scale, -0) && defaults.mode === api.Mode.Ready, "Default values preserve exact numbers and nominal types");
        const overrides = native.select(new api.Selection("", { enabled: null, biography: "", accountId: 0n }));
        check(overrides.enabled === null && overrides.biography === "" && overrides.accountId === 0n, "Explicit absence, empty text and zero override defaults");
        const inherited = Object.create({ biography: "ignored" });
        check(new api.Selection("", inherited).biography === "New user\0💡", "An inherited property does not count as a supplied field");
        check(native.select(new api.Selection("", { attachment: new Uint8Array() })).attachment.length === 0, "Present empty bytes remain present");
        check(native.select(null) === null && native.lookup(null) === null && native.lookup("") === "", "Absent and empty return values stay distinct");
        check(native.limit(null) === null && native.limit(0) === 0, "Optional scalar needs no byte values allocation");
        check(native.lookup("é\0💡") === "é\0💡", "Present UTF-8 survives");
        rejects(() => native.lookup("fail"), (error) => error.status === 13);
        rejects(() => native.lookup(), (error) => error instanceof TypeError || error.status === 1);
        rejects(() => native.limit(undefined), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", { enabled: undefined }), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", undefined), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", { accountId: null }), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", { accountId: undefined }), (error) => error instanceof TypeError);
        rejects(() => new api.Selection(), (error) => error instanceof api.PolyGlueError && error.status === 1);

        nativeOwner.withNativeOwner((owner) => {
            const scratch = wasm._malloc(32) >>> 0;
            const bytesIn = wasm._pg_wasm_values_create(2);
            const bytesOut = wasm._pg_wasm_values_create(2);

            try {
                const words = new DataView(wasm.HEAPU8.buffer);
                const call = () => wasm._pg_wasm_invoke_pg_web_preferences_call_preferences_lookup(owner, scratch, scratch + 16, bytesIn, bytesOut);
                words.setBigUint64(scratch, 2n, true);
                check(call() === 1, "Invalid presence tags are rejected");
                words.setBigUint64(scratch, 1n, true);
                check(call() === 1, "A present string requires an active byte slot");
                words.setBigUint64(scratch, 0n, true);
                check(call() === 0 && words.getBigUint64(scratch + 16, true) === 0n, "An absent string needs no byte slot");
            } finally {
                wasm._pg_wasm_values_release(bytesIn);
                wasm._pg_wasm_values_release(bytesOut);
                wasm._free(scratch);
            }
        });

        managedOwner = bindings.bindPreferences(context, {
            select: (input) => input,
            lookup: (query) => query,
            limit: (value) => value,
        });
        check(managedOwner.withNativeOwner((owner) => wasm._pg_fixture_check_host(owner)) === 0, "C++ invokes the JavaScript provider with nullable values");
    } finally {
        managedOwner?.close();
        native.close();
        nativeOwner.close();
        context.close();
    }
}
