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

export async function verifyInterop(createModule, { Access, Configuration, Envelope, Mode, PolyGlueError, PolyGlueStatus, Settings, loadBindings }) {
    let wasm;
    const { services } = await loadBindings(async (options) => {
        wasm = await createModule(options);
        return wasm;
    });
    check(wasm._polyglue_fixture_set_service() === 0, "C++ sets its configuration");
    const api = services.get(Configuration);
    const isRangeError = (error) => error instanceof RangeError;
    const access = Access.combine(Access.Read, Access.Remote);

    try {
        check(Object.isFrozen(Mode) && Object.isFrozen(Access), "Nominal declarations are immutable");
        check(Mode.fromRawValue(-2147483648) === Mode.Default, "Enum stores the assigned signed minimum");
        check(access === 2147483649 && access === Access.All && Access.combine() === Access.None, "Flags preserve bit 31 and zero");
        rejects(() => Access.fromBits(2), isRangeError);
        rejects(() => Access.fromBits(0x100000001), isRangeError);
        rejects(() => Mode.fromRawValue(42), isRangeError);
        rejects(() => new Settings(42, Access.Read), isRangeError);
        rejects(() => api.select(Mode.Default, 2), isRangeError);
        rejects(() => api.invalidResult(), (error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidDescriptor);

        const response = api.configure(new Envelope(new Settings(Mode.Default, access)));
        check(response.settings.mode === Mode.Default && response.settings.access === Access.All, "Nested nominal values survive a native round trip");
        check(api.select(Mode.Default, Access.None) === Mode.Current, "Zero survives a direct call");
        const scratch = wasm._malloc(56);
        check(scratch !== 0, "The raw-word check requires linear memory");

        try {
            check(wasm._polyglue_wasm_service_get_polyglue_modes_interface_configuration(scratch) === 0, "The configuration slot must give a native owner");
            const owner = [0, 8, 16, 24].map((offset) => new DataView(wasm.HEAPU8.buffer, scratch, 32).getBigUint64(offset, true));
            const argumentsAt = scratch + 32;
            const words = new DataView(wasm.HEAPU8.buffer, argumentsAt, 24);
            words.setBigUint64(0, 0x100000007n, true);
            words.setBigUint64(8, 1n, true);
            words.setBigUint64(16, 99n, true);
            check(wasm._polyglue_wasm_invoke_polyglue_modes_call_configuration_select(scratch, argumentsAt, argumentsAt + 16, 0, 0) === 1, "A wide enum word is rejected before narrowing");
            words.setBigUint64(0, 7n, true);
            words.setBigUint64(8, 0x100000001n, true);
            check(wasm._polyglue_wasm_invoke_polyglue_modes_call_configuration_select(scratch, argumentsAt, argumentsAt + 16, 0, 0) === 1, "A wide flags word is rejected before narrowing");
            check(words.getBigUint64(16, true) === 99n, "Rejected calls leave the result untouched");
            check(wasm._polyglue_wasm_provider_release(...owner) === 0, "The native owner must be released once");
        } finally {
            wasm._free(scratch);
        }
    } finally {
        api.close();
    }

    services.set(Configuration, {
        configure: (input) => input,
        invalidResult: () => Mode.Current,
        invalidFlags: () => Access.Read,
        select: (mode, flags) => flags === Access.None ? Mode.Current : mode,
    });

    try {
        check(wasm._polyglue_fixture_verify_service() === 0, "C++ calls JavaScript with direct and nested nominal values");
    } finally {
        services.clear(Configuration);
    }
}
