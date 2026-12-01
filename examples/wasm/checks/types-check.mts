import { Access, Denial, Failure, MODES, Mode, NAMES, SMALLEST, loadBindings } from "./bundle/polyglue-wasm.mjs";
import type { Bindings, Checker } from "./bundle/polyglue-wasm.mjs";

// A result is a discriminated union, so TypeScript reaches the value or the error only after checking ok.
export async function check(createModule: (options: Record<string, unknown>) => Promise<object>): Promise<number> {
    const bindings: Bindings = await loadBindings(createModule);
    const checker: Checker & { close(): void } = bindings.Checker.create();
    const modes: ReadonlyArray<Mode> = checker.modes([Mode.On, Mode.Auto]);
    const access: ReadonlyArray<Access> = checker.access([Access.Read, Access.combine(Access.Write, Access.Remote)]);
    const login = checker.login("ana");
    const reset = checker.reset("");
    let total = modes.length + access.length;

    if (login.ok) {
        total += login.value;
    } else {
        const denial: Denial = login.error;
        total += denial;
    }

    if (!reset.ok) {
        const failure: Failure = reset.error;
        total += failure.code;
    }

    const implementation: Checker = {
        modes: (input) => input,
        access: (input) => input,
        login: () => ({ ok: false, error: Denial.Expired }),
        reset: () => ({ ok: true }),
    };
    total += bindings.Checker.verify(implementation);

    const failed: ReturnType<Checker["login"]> = { ok: false, error: Denial.Locked };
    // @ts-expect-error A failure result has no value.
    const missing: number = failed.value;
    // @ts-expect-error A result needs its ok tag.
    const untagged: ReturnType<Checker["reset"]> = {};
    // @ts-expect-error A constant list is read-only.
    NAMES.push("c");
    // @ts-expect-error A list of enums does not accept a plain number.
    checker.modes([5]);
    const smallest: bigint = SMALLEST;
    const first: Mode | undefined = MODES[0];
    checker.close();
    return total + Number(smallest > 0n) + (first ?? 0) + missing + Number(untagged.ok);
}
