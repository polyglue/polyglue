function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

function rejects(operation, matches) {
    try {
        operation();
    } catch (error) {
        if (matches(error)) {
            return;
        }

        throw error;
    }

    throw new Error("The call was expected to fail");
}

export async function verifyInterop({ Sharing, Configuration, Envelope, Availability, PolyGlueError, PolyGlueStatus, Settings, ServiceRegistry: services }, wasm) {
    check(wasm._polyglue_fixture_set_service() === 0, "C++ sets its configuration");
    const api = services.get(Configuration);
    const isRangeError = (error) => error instanceof RangeError;
    const sharing = Sharing.combine(Sharing.Read, Sharing.Remote);

    check(Object.isFrozen(Availability) && Object.isFrozen(Sharing), "Nominal declarations are immutable");
    check(Availability.fromRawValue(-2147483648) === Availability.Default, "Enum stores the assigned signed minimum");
    check(sharing === 2147483649 && sharing === Sharing.All && Sharing.combine() === Sharing.None, "Flags preserve bit 31 and zero");
    rejects(() => Sharing.fromBits(2), isRangeError);
    rejects(() => Sharing.fromBits(0x100000001), isRangeError);
    rejects(() => Availability.fromRawValue(42), isRangeError);
    rejects(() => new Settings(42, Sharing.Read), isRangeError);
    rejects(() => api.select(Availability.Default, 2), isRangeError);
    rejects(() => api.invalidResult(), (error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidDescriptor);

    const response = api.configure(new Envelope(new Settings(Availability.Default, sharing)));
    check(response.settings.availability === Availability.Default && response.settings.sharing === Sharing.All, "Nested nominal values survive a native round trip");
    check(api.select(Availability.Default, Sharing.None) === Availability.Current, "Zero survives a direct call");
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

    services.set(Configuration, {
        configure: (input) => input,
        invalidResult: () => Availability.Current,
        invalidFlags: () => Sharing.Read,
        select: (availability, flags) => flags === Sharing.None ? Availability.Current : availability,
    });

    try {
        check(wasm._polyglue_fixture_verify_service() === 0, "C++ calls JavaScript with direct and nested nominal values");
    } finally {
        services.clear(Configuration);
    }
}
