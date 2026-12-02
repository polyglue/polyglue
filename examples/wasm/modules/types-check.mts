import { Account, Accounts, PolyGlue } from "./accounts/accounts.mjs";
import { Clock, Role, ServiceRegistry, User } from "./domain/domain.mjs";

// The accounts declarations use the domain types, and both modules reach the one app binary that PolyGlue loads.
export async function check(): Promise<number> {
    await PolyGlue.load();
    const service = Accounts.create();
    const user: User = service.find(1n);
    const role: Role = service.save(new Account(user, Role.Member));
    const clock: Clock = service.clock();
    ServiceRegistry.set(Clock, { now: () => 1n });

    // @ts-expect-error An account needs a domain user.
    new Account("ann", Role.Member);

    return Number(service.stamp({ now: () => 2n })) + role;
}
