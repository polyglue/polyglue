function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

// Feeds the generated probe adapter descriptors, offsets and words a typed caller can never produce, checks tickets across WASM instances, grows linear memory during a provider call and counts the JavaScript providers native code destroys.
export async function verifyInterop(generated, wasm, createModule) {
    const { ArithmeticFixture, Probe, Integers, Sample, ServiceRegistry: services } = generated;
    const unsignedMax = (1n << 64n) - 1n;
    const signedMin = -(1n << 63n);
    const signedMax = (1n << 63n) - 1n;
    let destroyed = 0;

    // The bridge reads its host functions from the module at each call, so the check counts the providers native code destroys.
    const drop = wasm.polyglueDrop;
    wasm.polyglueDrop = (key) => {
        drop(key);
        destroyed += 1;
    };
    const other = await createModule({});

    const contract = Probe[Symbol.for("polyglue.codec")].contract;

    check(wasm[contract.entry](0n, 0n, 0n, 0n) === 6, "The compiled adapter must reject a foreign descriptor");
    check(wasm._polyglue_wasm_service_get_arithmetic_probe(0) === 1, "A null offset must fail");
    check(wasm._polyglue_wasm_service_get_arithmetic_probe(3) === 1, "An unaligned offset must fail");
    check(wasm._polyglue_wasm_service_get_arithmetic_probe(wasm.HEAPU8.length - 8) === 1, "An incomplete output span must fail");

    ArithmeticFixture.setNative();
    const scratch = wasm._malloc(128);
    check(scratch !== 0, "The boundary checks need a word buffer");

    try {
        check(wasm._polyglue_wasm_service_get_arithmetic_probe(scratch) === 0, "The probe slot must give a native owner");
        const words = [0, 8, 16, 24].map((offset) => new DataView(wasm.HEAPU8.buffer, scratch, 32).getBigUint64(offset, true));
        check(other._polyglue_wasm_provider_release(...words) === 3, "The core must reject a ticket from another WASM instance");

        const argumentsAt = scratch + 32;
        const packed = new DataView(wasm.HEAPU8.buffer, argumentsAt, 48);
        packed.setBigUint64(0, 0n, true);
        packed.setBigUint64(8, 0n, true);
        packed.setBigUint64(16, 17n, true);
        packed.setBigUint64(24, 256n, true);
        check(wasm._polyglue_wasm_invoke_arithmetic_probe_echo(scratch, argumentsAt, argumentsAt + 48, 0, 0) === 1, "A noncanonical boolean must fail before narrowing");
        packed.setBigUint64(24, 1n, true);
        packed.setBigUint64(32, 1n << 32n, true);
        packed.setBigUint64(40, 0n, true);
        check(wasm._polyglue_wasm_invoke_arithmetic_probe_echo(scratch, argumentsAt, argumentsAt + 48, 0, 0) === 1, "A float32 carrier with high bits must fail");
        check(wasm._polyglue_wasm_provider_release(...words) === 0, "The native owner must be released once");
    } finally {
        wasm._free(scratch);
    }

    let grew = false;
    services.set(Probe, {
        echo(value) {
            const memory = wasm.HEAPU8.buffer;
            const reserve = wasm._malloc(wasm.HEAPU8.length) >>> 0;
            check(reserve !== 0, "The check forced a memory growth");
            wasm._free(reserve);
            grew = wasm.HEAPU8.buffer !== memory;
            return new Sample(new Integers(signedMax, value.values.unsignedValue), value.index, !value.enabled, 2 ** -149, NaN);
        },
        select: () => unsignedMax,
        reset() {},
    });
    ArithmeticFixture.verify();
    check(grew, "The provider must grow linear memory during the call");
    const retained = services.get(Probe);
    check(destroyed === 0 && retained !== undefined, "The slot keeps the JavaScript provider");
    services.clear(Probe);
    check(destroyed === 1, "Clearing the slot must release the JavaScript provider");

    services.set(Probe, {
        echo: () => new Sample(new Integers(signedMin, unsignedMax), 17, true, 0, 0),
        select: () => 0n,
        reset() {},
    });
    services.clear(Probe);
    check(destroyed === 2, "Every released provider is destroyed once");
}
