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

const settle = () => new Promise((resolve) => setTimeout(resolve, 0));

// JavaScript and C++ take turns setting the probe service. Every caller reaches the latest one, and observers hear each change.
async function verifyServices(createModule, { Probe, Integers, Sample, PolyGlueError, PolyGlueStatus, loadBindings }) {
    const hasStatus = (status) => (error) => error instanceof PolyGlueError && error.status === status;
    const unsignedMax = (1n << 64n) - 1n;
    const signedMin = -(1n << 63n);
    const signedMax = (1n << 63n) - 1n;
    const highBit = 1n << 63n;
    let wasm;
    const { services } = await loadBindings(async (options) => {
        wasm = await createModule(options);
        return wasm;
    });
    let signals = 0;
    let resets = 0;
    const observation = services.observe(Probe, () => {
        signals += 1;
    });

    check(!services.contains(Probe), "The probe slot starts empty");
    const probe = services.get(Probe);
    rejects(() => probe.reset(), hasStatus(PolyGlueStatus.MissingService));

    services.set(Probe, {
        echo(value) {
            check(value.values.signedValue === signedMin && value.values.unsignedValue === unsignedMax, "The service lost exact values");
            return new Sample(new Integers(signedMax, value.values.unsignedValue), value.index, !value.enabled, 2 ** -149, NaN);
        },
        select(value) {
            check(value === highBit, "The service lost the high bit");
            return unsignedMax;
        },
        reset() {
            resets += 1;
        },
    });
    check(signals === 0, "Listeners never run inside the call that changed the service");
    await settle();
    check(signals === 1 && services.contains(Probe), "Setting the service must signal observers");

    probe.reset();
    check(resets === 1, "JavaScript reaches its own service through the slot");
    check(wasm._polyglue_fixture_service_verify() === 0 && resets === 2, "C++ must reach the JavaScript service");

    services.notify(Probe);
    await settle();
    check(signals === 2, "Notify must signal observers");

    check(wasm._polyglue_fixture_service_set_native() === 0, "C++ replaces the service");
    await settle();
    check(signals === 3 && probe.select(unsignedMax) === signedMax, "Every caller reaches the latest implementation");

    services.clear(Probe);
    await settle();
    check(signals === 4 && !services.contains(Probe), "Clearing empties the slot and signals observers");
    rejects(() => probe.reset(), hasStatus("missingService"));

    observation.close();
    services.notify(Probe);
    await settle();
    check(signals === 4, "A closed observation receives no signals");
    probe.close();
    rejects(() => services.get(Integers), (error) => error instanceof TypeError);
}

export async function verifyInterop(createModule, generated) {
    await verifyServices(createModule, generated);
    const { Probe, Integers, Sample, PolyGlueError, PolyGlueStatus, loadBindings } = generated;
    const hasStatus = (status) => (error) => error instanceof PolyGlueError && error.status === status;
    const unsignedMax = (1n << 64n) - 1n;
    const signedMin = -(1n << 63n);
    const signedMax = (1n << 63n) - 1n;
    const highBit = 1n << 63n;
    let wasm;
    let destroyed = 0;

    const { services } = await loadBindings(async (options) => {
        wasm = await createModule({
            ...options,
            polyglueDrop(key) {
                options.polyglueDrop(key);
                destroyed += 1;
            },
        });
        return wasm;
    });
    let other;
    await loadBindings(async (options) => {
        other = await createModule(options);
        return other;
    });

    check(wasm[generated.polyglueContract.entry](0n, 0n, 0n, 0n) === 6, "The compiled adapter must reject a foreign descriptor");
    check(wasm._polyglue_wasm_service_get_polyglue_arithmetic_interface_probe(0) === 1, "A null offset must fail");
    check(wasm._polyglue_wasm_service_get_polyglue_arithmetic_interface_probe(3) === 1, "An unaligned offset must fail");
    check(wasm._polyglue_wasm_service_get_polyglue_arithmetic_interface_probe(wasm.HEAPU8.length - 8) === 1, "An incomplete output span must fail");

    check(wasm._polyglue_fixture_service_set_native() === 0, "C++ sets its probe");
    const native = services.get(Probe);
    const scratch = wasm._malloc(128);
    check(scratch !== 0, "The boundary checks need a word buffer");

    try {
        check(wasm._polyglue_wasm_service_get_polyglue_arithmetic_interface_probe(scratch) === 0, "The probe slot must give a native owner");
        const words = [0, 8, 16, 24].map((offset) => new DataView(wasm.HEAPU8.buffer, scratch, 32).getBigUint64(offset, true));
        check(other._polyglue_wasm_provider_release(...words) === 3, "The core must reject a ticket from another WASM instance");

        const argumentsAt = scratch + 32;
        const packed = new DataView(wasm.HEAPU8.buffer, argumentsAt, 48);
        packed.setBigUint64(0, 0n, true);
        packed.setBigUint64(8, 0n, true);
        packed.setBigUint64(16, 17n, true);
        packed.setBigUint64(24, 256n, true);
        check(wasm._polyglue_wasm_invoke_polyglue_arithmetic_call_probe_echo(scratch, argumentsAt, argumentsAt + 48, 0, 0) === 1, "A noncanonical boolean must fail before narrowing");
        packed.setBigUint64(24, 1n, true);
        packed.setBigUint64(32, 1n << 32n, true);
        packed.setBigUint64(40, 0n, true);
        check(wasm._polyglue_wasm_invoke_polyglue_arithmetic_call_probe_echo(scratch, argumentsAt, argumentsAt + 48, 0, 0) === 1, "A float32 carrier with high bits must fail");
        check(wasm._polyglue_wasm_provider_release(...words) === 0, "The native owner must be released once");
    } finally {
        wasm._free(scratch);
    }

    const input = new Sample(new Integers(signedMin, unsignedMax), 17, true, -0, Infinity);
    const echoed = native.echo(input);
    check(echoed.values.signedValue === signedMin && echoed.values.unsignedValue === unsignedMax && echoed.index === 17 && echoed.enabled === true, "The native record round trip lost precision");
    check(Object.is(echoed.ratio, -0) && echoed.precision === Infinity, "The native call lost negative zero or infinity");
    const rounded = native.echo(new Sample(input.values, 17, true, 1 + 2 ** -24, NaN));
    check(rounded.ratio === 1 && Number.isNaN(rounded.precision), "The midpoint must round to even and preserve NaN");
    const subnormal = native.echo(new Sample(input.values, 17, true, 2 ** -149, -0));
    check(subnormal.ratio === 2 ** -149 && Object.is(subnormal.precision, -0), "Float32 subnormals and float64 signed zero must survive");
    rejects(() => new Sample(input.values, 17, true, 2 ** 128, 0), (error) => error instanceof RangeError);
    rejects(() => new Sample(input.values, 17, true, false, 0), (error) => error instanceof TypeError);
    check(Object.isFrozen(echoed) && Object.isFrozen(echoed.values), "Returned records must be immutable");
    check(native.select(unsignedMax) === signedMax, "The scalar round trip lost the unsigned high bit");
    rejects(() => native.select(1), (error) => error instanceof TypeError);
    rejects(() => native.select(1n << 64n), (error) => error instanceof RangeError);
    rejects(() => native.echo({ values: input.values, index: 17 }), (error) => error instanceof TypeError);
    rejects(() => native.echo(new Sample(input.values, -1, false, 0, 0)), hasStatus(PolyGlueStatus.ProviderFailed));
    rejects(() => new Sample(input.values, 17, 1, 0, 0), (error) => error instanceof TypeError);
    native.reset();
    native.close();
    rejects(() => native.reset(), hasStatus(PolyGlueStatus.StaleHandle));

    let resets = 0;
    services.set(Probe, {
        echo(value) {
            check(value.values.signedValue === signedMin && value.values.unsignedValue === unsignedMax, "The host provider lost exact values");
            const memory = wasm.HEAPU8.buffer;
            check(wasm._polyglue_fixture_grow() === 1 && wasm.HEAPU8.buffer !== memory, "The provider must grow linear memory during the call");
            check(Object.is(value.ratio, -0) && value.precision === Infinity, "The host provider lost floating-point classification");
            return new Sample(new Integers(signedMax, value.values.unsignedValue), value.index, !value.enabled, 2 ** -149, NaN);
        },
        select(value) {
            check(value === highBit, "The host provider lost the high bit");
            return unsignedMax;
        },
        reset() {
            resets += 1;
        },
    });
    check(wasm._polyglue_fixture_service_verify() === 0 && resets === 1, "The native consumer must call all host operations");
    const retained = services.get(Probe);
    check(destroyed === 0, "The slot keeps the JavaScript provider");
    services.clear(Probe);
    check(destroyed === 1, "Clearing the slot must release the JavaScript provider");
    rejects(() => retained.reset(), hasStatus(PolyGlueStatus.MissingService));
    retained.close();

    services.set(Probe, {
        echo() {
            throw new Error("Provider error");
        },
        select() {
            return Promise.resolve(0n);
        },
        reset() {},
    });
    const caller = services.get(Probe);
    rejects(() => caller.echo(input), hasStatus(PolyGlueStatus.ProviderFailed));
    rejects(() => caller.select(0n), hasStatus(PolyGlueStatus.ProviderFailed));
    caller.close();
    services.clear(Probe);
    check(destroyed === 2, "Every released provider is destroyed once");
}
