function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

// Feeds the generated enum and flags adapter raw words wider than 32 bits, which a typed caller can never produce.
export async function verifyInterop({ ConfigurationFixture }, wasm) {
    ConfigurationFixture.setService();

    const scratch = wasm._malloc(56);
    check(scratch !== 0, "The raw-word check requires linear memory");

    try {
        check(wasm._polyglue_wasm_service_get_household_configuration(scratch) === 0, "The configuration slot must give a native owner");
        const owner = [0, 8, 16, 24].map((offset) => new DataView(wasm.HEAPU8.buffer, scratch, 32).getBigUint64(offset, true));
        const argumentsAt = scratch + 32;
        const words = new DataView(wasm.HEAPU8.buffer, argumentsAt, 24);
        words.setBigUint64(0, 0x100000007n, true);
        words.setBigUint64(8, 1n, true);
        words.setBigUint64(16, 99n, true);
        check(wasm._polyglue_wasm_invoke_household_configuration_select(scratch, argumentsAt, argumentsAt + 16, 0, 0) === 1, "A wide enum word is rejected before narrowing");
        words.setBigUint64(0, 7n, true);
        words.setBigUint64(8, 0x100000001n, true);
        check(wasm._polyglue_wasm_invoke_household_configuration_select(scratch, argumentsAt, argumentsAt + 16, 0, 0) === 1, "A wide flags word is rejected before narrowing");
        check(words.getBigUint64(16, true) === 99n, "Rejected calls leave the result untouched");
        check(wasm._polyglue_wasm_provider_release(...owner) === 0, "The native owner must be released once");
    } finally {
        wasm._free(scratch);
    }
}
