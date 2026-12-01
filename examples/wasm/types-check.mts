import { Integers, PolyGlueError, PolyGlueStatus, Sample } from "./bundle/polyglue-wasm.mjs";
import { Probe } from "./bundle/polyglue-wasm.mjs";
import type { Bindings } from "./bundle/polyglue-wasm.mjs";

export function checkTypes(bindings: Bindings) {
    const context = bindings.openContext();
    const provider: Probe = {
        echo(input) {
            return new Sample(new Integers(input.values.signedValue, input.values.unsignedValue), input.index, input.enabled, input.ratio, input.precision);
        },
        select(value) {
            return value;
        },
        reset() {},
    };
    const owner = bindings.bindProbe(context, provider);
    const proxy = bindings.connectProbe(owner);
    const result: bigint = proxy.select(1n);
    // @ts-expect-error A 64-bit value uses bigint.
    proxy.select(1);
    // @ts-expect-error A context does not own a provider.
    bindings.connectProbe(context);
    // @ts-expect-error A boolean field requires a JavaScript boolean.
    new Sample(new Integers(0n, 1n), 2, 1, 0, 0);
    // @ts-expect-error A returned record is immutable.
    proxy.echo(new Sample(new Integers(0n, 1n), 2, false, -0, Infinity)).index = 10;
    proxy.close();
    owner.close();
    context.close();

    bindings.services.set(Probe, provider);
    const service: Probe & { close(): void } = bindings.services.get(Probe);
    const present: boolean = bindings.services.contains(Probe);
    const observation = bindings.services.observe(Probe, () => {});
    // @ts-expect-error A service implementation must match its interface.
    bindings.services.set(Probe, { reset() {} });
    observation.close();
    service.close();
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
