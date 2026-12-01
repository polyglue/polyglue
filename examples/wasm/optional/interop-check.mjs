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
    const { services } = await api.loadBindings(async (options) => {
        wasm = await createModule(options);
        return wasm;
    });
    check(wasm._polyglue_fixture_set_service() === 0, "C++ sets its preferences");
    const native = services.get(api.Preferences);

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
        check(defaults.switches instanceof Uint8Array && defaults.switches[0] === 1 && defaults.switches[1] === 0, "Boolean defaults use checked bytes");
        check(defaults.samples === null && defaults.maxima instanceof BigUint64Array && defaults.maxima[0] === 18446744073709551615n, "Array defaults preserve absence and uint64 precision");
        const samples = new Float32Array([-0, Infinity, NaN]);
        const packet = new api.Selection("", { samples });
        samples.fill(2);
        const received = native.select(packet);
        received.samples.fill(3);
        check(Object.is(received.samples[0], -0) && received.samples[1] === Infinity && Number.isNaN(received.samples[2]), "Array fields snapshot input and access");
        check(native.select(new api.Selection("", { samples: new Float32Array() })).samples.length === 0, "An empty array stays present");
        const wide = native.wide(new BigUint64Array([18446744073709551615n, 9007199254740993n]));
        check(wide instanceof BigUint64Array && wide[0] === 18446744073709551615n && wide[1] === 9007199254740993n, "Direct array calls preserve exact uint64 values");
        const sequence = native.sequence([wide[0], wide[1], wide[0]]);
        check(Array.isArray(sequence) && sequence.length === 3 && sequence[0] === wide[0] && sequence[1] === wide[1] && sequence[2] === wide[0], "Lists preserve exact uint64 values, order and duplicates");
        check(native.sequence([]).length === 0 && defaults.digits[1] === wide[1] && defaults.decisions.join(",") === "true,false,true", "List defaults and present empty lists use ordinary arrays");
        const rates = [-0, Infinity, NaN, 0.1];
        const withRates = new api.Selection("", { rates });
        rates.fill(1);
        const returnedRates = native.select(withRates);
        returnedRates.rates.fill(2);
        check(Object.is(returnedRates.rates[0], -0) && returnedRates.rates[1] === Infinity && Number.isNaN(returnedRates.rates[2]) && returnedRates.rates[3] === Math.fround(0.1), "List fields snapshot input and access with float32 semantics");
        check(defaults.rates === null && native.select(new api.Selection("", { rates: [] })).rates.length === 0, "Optional lists distinguish absence and empty");
        const text = "\ufeffe\u0301\0💡";
        const texts = native.texts([text, "", text]);
        check(texts.length === 3 && texts[0] === text && texts[1] === "" && texts[2] === text && native.texts([]).length === 0, "Text lists preserve exact Unicode, duplicates and empties");
        check(defaults.names.join("|") === "New user\0💡||New user\0💡" && defaults.blobs === null, "Text list defaults preserve order and optional bytes lists are absent");
        const leaf = new Uint8Array([0, 255]);
        const blobs = [leaf, new Uint8Array(), leaf];
        const supplied = new api.Selection("", { blobs });
        leaf.fill(7);
        blobs.pop();
        const copied = native.select(supplied);
        const field = copied.blobs;
        field[0].fill(9);
        field.pop();
        check(copied.blobs.length === 3 && copied.blobs[0][1] === 255 && copied.blobs[1].length === 0 && copied.blobs[2][1] === 255, "Records snapshot the list and every mutable byte element");
        const binary = native.binary(copied.blobs);
        binary[0].fill(8);
        check(binary[2][1] === 255 && copied.blobs[0][1] === 255 && native.binary([]).length === 0, "Byte list results have independent elements");
        const overrides = native.select(new api.Selection("", { enabled: null, biography: "", accountId: 0n }));
        check(overrides.enabled === null && overrides.biography === "" && overrides.accountId === 0n, "Explicit absence, empty text and zero override defaults");
        const inherited = Object.create({ biography: "ignored" });
        check(new api.Selection("", inherited).biography === "New user\0💡", "An inherited property does not count as a supplied field");
        check(native.select(new api.Selection("", { attachment: new Uint8Array() })).attachment.length === 0, "Present empty bytes remain present");
        check(native.select(null) === null && native.lookup(null) === null && native.lookup("") === "", "Absent and empty return values stay distinct");
        check(native.limit(null) === null && native.limit(0) === 0, "Optional scalar needs no byte values allocation");
        check(native.lookup("é\0💡") === "é\0💡", "Present UTF-8 survives");
        rejects(() => native.lookup("fail"), (error) => error.status === "providerFailed");
        rejects(() => native.lookup(), (error) => error instanceof TypeError || error.status === "invalidArgument");
        rejects(() => native.limit(undefined), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", { enabled: undefined }), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", undefined), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", { accountId: null }), (error) => error instanceof TypeError);
        rejects(() => new api.Selection("", { accountId: undefined }), (error) => error instanceof TypeError);
        rejects(() => new api.Selection(), (error) => error instanceof api.PolyGlueError && error.status === "invalidArgument");
        rejects(() => new api.Selection("", { switches: new Uint8Array([2]) }), (error) => error.status === "invalidArgument");
        rejects(() => new api.Selection("", { samples: new Float64Array(1) }), (error) => error.status === "invalidArgument");
        rejects(() => native.wide([1n]), (error) => error.status === "invalidArgument");
        rejects(() => native.sequence(wide), (error) => error.status === "invalidArgument");
        rejects(() => native.sequence([1]), (error) => error.status === "invalidArgument");
        rejects(() => native.sequence([-1n]), (error) => error.status === "invalidArgument");
        rejects(() => native.sequence(new Array(1)), (error) => error.status === "invalidArgument");
        rejects(() => native.sequence(new Array(8_388_609)), (error) => error.status === "resourceExhausted");
        rejects(() => new api.Selection("", { decisions: [1] }), (error) => error.status === "invalidArgument");
        rejects(() => new api.Selection("", { rates: [Number.MAX_VALUE] }), (error) => error.status === "invalidArgument");
        rejects(() => native.texts(["\ud800"]), (error) => error.status === "invalidArgument");
        rejects(() => native.texts(new Array(4_194_305)), (error) => error.status === "resourceExhausted");
        const largeText = "x".repeat(32 * 1024 * 1024);
        rejects(() => native.texts([largeText, largeText]), (error) => error.status === "resourceExhausted");
        rejects(() => native.binary([[0]]), (error) => error.status === "invalidArgument");
        const detached = new BigUint64Array(1);
        structuredClone(detached, { transfer: [detached.buffer] });
        rejects(() => native.wide(detached), (error) => error.status === "invalidArgument");
        if (typeof SharedArrayBuffer === "function") {
            rejects(() => native.wide(new BigUint64Array(new SharedArrayBuffer(8))), (error) => error.status === "invalidArgument");
        }

        {
            const owner = wasm._malloc(32) >>> 0;
            const scratch = wasm._malloc(32) >>> 0;
            const bytesIn = wasm._polyglue_wasm_values_create(2);
            const bytesOut = wasm._polyglue_wasm_values_create(2);
            const packedIn = wasm._polyglue_wasm_values_create(1);
            const packedOut = wasm._polyglue_wasm_values_create(1);

            try {
                check(wasm._polyglue_wasm_service_get_polyglue_web_preferences_interface_preferences(owner) === 0, "The preferences slot must give a native owner");
                const words = new DataView(wasm.HEAPU8.buffer);
                const call = () => wasm._polyglue_wasm_invoke_polyglue_web_preferences_call_preferences_lookup(owner, scratch, scratch + 16, bytesIn, bytesOut);
                words.setBigUint64(scratch, 2n, true);
                check(call() === 1, "Invalid presence tags are rejected");
                words.setBigUint64(scratch, 1n, true);
                check(call() === 1, "A present string requires an active byte slot");
                words.setBigUint64(scratch, 0n, true);
                check(call() === 0 && words.getBigUint64(scratch + 16, true) === 0n, "An absent string needs no byte slot");
                check(wasm._polyglue_wasm_values_allocate(bytesIn, 0, 3, scratch + 24) === 0, "Allocate a malformed array slot");
                const malformed = wasm._polyglue_wasm_invoke_polyglue_web_preferences_call_preferences_wide(owner, scratch, scratch + 16, bytesIn, bytesOut);
                check(malformed === 1, "The native adapter rejects a uint64 array with a partial element");
                const malformedList = wasm._polyglue_wasm_invoke_polyglue_web_preferences_call_preferences_sequence(owner, scratch, scratch + 16, bytesIn, bytesOut);
                check(malformedList === 1, "The native adapter rejects a uint64 list with a partial element");
                check(wasm._polyglue_wasm_values_allocate(packedIn, 0, 17, scratch + 24) === 0, "Allocate a single-element packed list");
                const heap = new DataView(wasm.HEAPU8.buffer);
                const packed = heap.getUint32(scratch + 24, true);
                const invokeText = () => wasm._polyglue_wasm_invoke_polyglue_web_preferences_call_preferences_texts(owner, scratch, scratch + 16, packedIn, packedOut);
                heap.setBigUint64(packed, 0xffffffffffffffffn, true);
                check(invokeText() === 1, "The native adapter bounds the packed list count");
                heap.setBigUint64(packed, 1n, true);
                heap.setBigUint64(packed + 8, 2n, true);
                check(invokeText() === 1, "The native adapter rejects an offset beyond the packed payload");
                heap.setBigUint64(packed + 8, 0n, true);
                check(invokeText() === 1, "The native adapter rejects an unused payload byte");
                heap.setBigUint64(packed + 8, 1n, true);
                heap.setUint8(packed + 16, 255);
                check(invokeText() === 1, "The native adapter rejects malformed packed UTF-8");
                const ownerWords = [0, 8, 16, 24].map((offset) => new DataView(wasm.HEAPU8.buffer, owner, 32).getBigUint64(offset, true));
                check(wasm._polyglue_wasm_provider_release(...ownerWords) === 0, "The native owner must be released once");
            } finally {
                wasm._polyglue_wasm_values_release(packedIn);
                wasm._polyglue_wasm_values_release(packedOut);
                wasm._polyglue_wasm_values_release(bytesIn);
                wasm._polyglue_wasm_values_release(bytesOut);
                wasm._free(scratch);
                wasm._free(owner);
            }
        }

        services.set(api.Preferences, {
            select: (input) => input,
            lookup: (query) => query,
            limit: (value) => value,
            wide: (input) => input,
            sequence: (input) => input[0] === 42n ? new BigUint64Array([42n]) : input,
            texts: (input) => input,
            binary: (input) => input,
        });
        check(wasm._polyglue_fixture_verify_service() === 0, "C++ invokes the JavaScript provider with nullable values and scalar arrays");
    } finally {
        native.close();
        services.clear(api.Preferences);
    }
}
