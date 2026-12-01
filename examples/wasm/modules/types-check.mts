import { Account, loadBindings } from "./accounts/polyglue-wasm.mjs";
import { Clock, Role, User, attachBindings } from "./domain/polyglue-wasm.mjs";
import type { Bindings } from "./accounts/polyglue-wasm.mjs";

// The accounts declarations use the domain types, and the attached domain bindings are typed by the domain module.
export async function check(createModule: (options: Record<string, unknown>) => Promise<object>): Promise<number> {
    const bindings: Bindings = await loadBindings(createModule);
    const domain = attachBindings(bindings);
    const service = bindings.Accounts.create();
    const user: User = service.find(1n);
    const role: Role = service.save(new Account(user, Role.Member));
    const clock: Clock & { close(): void } = service.clock();
    domain.services.set(Clock, { now: () => 1n });

    // @ts-expect-error An account needs a domain user.
    new Account("ann", Role.Member);

    clock.close();
    return Number(service.stamp({ now: () => 2n })) + role;
}
