import { Integers, PolyGlue, PolyGlueError, PolyGlueStatus, Probe, Sample, ServiceRegistry } from "./bundle/arithmetic.mjs";

export async function checkTypes(): Promise<bigint> {
    await PolyGlue.load(new URL("./arithmetic_native.wasm", import.meta.url));
    const provider: Probe = {
        echo(input) {
            return new Sample(new Integers(input.values.signedValue, input.values.unsignedValue), input.index, input.enabled, input.ratio, input.precision);
        },
        select(value) {
            return value;
        },
        reset() {},
    };

    ServiceRegistry.set(Probe, provider);
    const service: Probe = ServiceRegistry.get(Probe);
    const result: bigint = service.select(1n);
    // @ts-expect-error A 64-bit value uses bigint.
    service.select(1);
    // @ts-expect-error A boolean field requires a JavaScript boolean.
    new Sample(new Integers(0n, 1n), 2, 1, 0, 0);
    // @ts-expect-error A returned record is immutable.
    service.echo(new Sample(new Integers(0n, 1n), 2, false, -0, Infinity)).index = 10;
    // @ts-expect-error PolyGlue only loads the app binary.
    PolyGlue.openContext();
    // @ts-expect-error The location is a string or a URL.
    void PolyGlue.load(7);
    const present: boolean = ServiceRegistry.contains(Probe);
    const observation = ServiceRegistry.observe(Probe, () => {});
    // @ts-expect-error A service implementation must match its interface.
    ServiceRegistry.set(Probe, { reset() {} });
    observation.close();
    return present ? result : 0n;
}

export function checkStatus(failure: unknown): boolean {
    const missing: PolyGlueStatus = new PolyGlueError(PolyGlueStatus.MissingService).status;
    const literal: PolyGlueStatus = "missingService";
    // @ts-expect-error A failure never carries the ok status.
    const ok = new PolyGlueError("ok");
    // @ts-expect-error A status is a camelCase name, not a C constant.
    const constant = new PolyGlueError("MISSING_SERVICE");
    return failure instanceof PolyGlueError && failure.status === missing && missing === literal && ok !== constant;
}
