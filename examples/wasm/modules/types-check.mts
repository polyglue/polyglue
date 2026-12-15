import { Account, Accounts, PolyGlue, TallyAccount } from "./accounts/accounts.mjs";
import { Clock, Role, Score, ServiceRegistry, TallyInt32, User } from "./domain/domain.mjs";

// The accounts declarations use the domain types, and both modules reach the one app binary that PolyGlue loads.
export async function check(): Promise<number> {
    await PolyGlue.load();
    const service = Accounts.create();
    const user: User = service.find(1n);
    const role: Role = service.save(new Account(user, Role.Member));
    const clock: Clock = service.clock();
    const counted: TallyInt32 = service.visit(new Score(80, 2));
    const recounted: TallyAccount = service.recount(new TallyAccount(new Account(user, Role.Admin), 4));
    ServiceRegistry.set(Clock, { now: () => 1n });

    // @ts-expect-error An account needs a domain user.
    new Account("ann", Role.Member);

    return Number(service.stamp({ now: () => 2n })) + role + counted.visits + recounted.visits;
}
