import { Account, Accounts, PolyGlue, TallyAccount, TallyClock, TallyListAccount, TallyOptionalAccount } from "@accounts/accounts";
import { Clock, Role, Score, ServiceRegistry, TallyInt32, User } from "@accounts/domain";

// The declarations of the accounts package use the types of the domain package, and both packages reach the one app binary that PolyGlue loads.
export async function check(): Promise<number> {
    await PolyGlue.load();
    const service = Accounts.create();
    const user: User = service.find(1n);
    const role: Role = service.save(new Account(user, Role.Member));
    const clock: Clock = service.clock();
    const counted: TallyInt32 = service.visit(new Score(80, 2));
    const recounted: TallyAccount = service.recount(new TallyAccount(new Account(user, Role.Admin), 4));
    const relayed: TallyClock = service.relay(new TallyClock(clock, 1));
    const last: TallyOptionalAccount = service.latest(new TallyListAccount([new Account(user, Role.Admin)], 2));
    ServiceRegistry.set(Clock, { now: () => 1n });

    // @ts-expect-error An account needs a domain user.
    new Account("ann", Role.Member);

    return Number(service.stamp({ now: () => 2n })) + role + counted.visits + recounted.visits + last.visits + relayed.visits;
}
