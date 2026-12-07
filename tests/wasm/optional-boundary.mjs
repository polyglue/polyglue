function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

// Feeds the generated optional, array and list adapters raw words a typed caller can never produce: bad presence tags, partial elements and malformed packed lists.
export async function verifyInterop(api, wasm) {
    api.PreferencesFixture.setService();

    const owner = wasm._malloc(32) >>> 0;
    const scratch = wasm._malloc(32) >>> 0;
    const bytesIn = wasm._polyglue_wasm_values_create(2);
    const bytesOut = wasm._polyglue_wasm_values_create(2);
    const packedIn = wasm._polyglue_wasm_values_create(1);
    const packedOut = wasm._polyglue_wasm_values_create(1);

    try {
        check(wasm._polyglue_wasm_service_get_web_preferences_preferences(owner) === 0, "The preferences slot must give a native owner");
        const words = new DataView(wasm.HEAPU8.buffer);
        const call = () => wasm._polyglue_wasm_invoke_web_preferences_preferences_lookup(owner, scratch, scratch + 16, bytesIn, bytesOut);
        words.setBigUint64(scratch, 2n, true);
        check(call() === 1, "Invalid presence tags are rejected");
        words.setBigUint64(scratch, 1n, true);
        check(call() === 1, "A present string requires an active byte slot");
        words.setBigUint64(scratch, 0n, true);
        check(call() === 0 && words.getBigUint64(scratch + 16, true) === 0n, "An absent string needs no byte slot");
        check(wasm._polyglue_wasm_values_allocate(bytesIn, 0, 3, scratch + 24) === 0, "Allocate a malformed array slot");
        const malformed = wasm._polyglue_wasm_invoke_web_preferences_preferences_wide(owner, scratch, scratch + 16, bytesIn, bytesOut);
        check(malformed === 1, "The native adapter rejects a uint64 array with a partial element");
        const malformedList = wasm._polyglue_wasm_invoke_web_preferences_preferences_sequence(owner, scratch, scratch + 16, bytesIn, bytesOut);
        check(malformedList === 1, "The native adapter rejects a uint64 list with a partial element");
        check(wasm._polyglue_wasm_values_allocate(packedIn, 0, 17, scratch + 24) === 0, "Allocate a single-element packed list");
        const heap = new DataView(wasm.HEAPU8.buffer);
        const packed = heap.getUint32(scratch + 24, true);
        const invokeText = () => wasm._polyglue_wasm_invoke_web_preferences_preferences_texts(owner, scratch, scratch + 16, packedIn, packedOut);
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
