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

export async function verifyInterop(createModule, { Access, Envelope, Mode, PolyGlueError, Settings, loadBindings }) {
    let wasm;
    const bindings = await loadBindings(async (options) => {
        wasm = await createModule(options);
        return wasm;
    });
    const context = bindings.openContext();
    const owner = bindings.bindNative(context, wasm._polyglue_fixture_bind);
    const api = bindings.connectConfiguration(owner);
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
        rejects(() => api.invalidResult(), (error) => error instanceof PolyGlueError && error.status === "invalidDescriptor");

        const response = api.configure(new Envelope(new Settings(Mode.Default, access)));
        check(response.settings.mode === Mode.Default && response.settings.access === Access.All, "Nested nominal values survive a native round trip");
        check(api.select(Mode.Default, Access.None) === Mode.Current, "Zero survives a direct call");
        owner.withNativeOwner((address) => {
            const scratch = wasm._malloc(24);
            check(scratch !== 0, "The raw-word check requires linear memory");

            try {
                const words = new DataView(wasm.HEAPU8.buffer, scratch, 24);
                words.setBigUint64(0, 0x100000007n, true);
                words.setBigUint64(8, 1n, true);
                words.setBigUint64(16, 99n, true);
                check(wasm._polyglue_wasm_invoke_polyglue_modes_call_configuration_select(address, scratch, scratch + 16, 0, 0) === 1, "A wide enum word is rejected before narrowing");
                words.setBigUint64(0, 7n, true);
                words.setBigUint64(8, 0x100000001n, true);
                check(wasm._polyglue_wasm_invoke_polyglue_modes_call_configuration_select(address, scratch, scratch + 16, 0, 0) === 1, "A wide flags word is rejected before narrowing");
                check(words.getBigUint64(16, true) === 99n, "Rejected calls leave the result untouched");
            } finally {
                wasm._free(scratch);
            }
        });
    } finally {
        api.close();
        owner.close();
    }

    const host = bindings.bindConfiguration(context, {
        configure: (input) => input,
        invalidResult: () => Mode.Current,
        invalidFlags: () => Access.Read,
        select: (mode, flags) => flags === Access.None ? Mode.Current : mode,
    });

    try {
        check(host.withNativeOwner(wasm._polyglue_fixture_check_host) === 0, "C++ calls JavaScript with direct and nested nominal values");
    } finally {
        host.close();
        context.close();
    }
}
