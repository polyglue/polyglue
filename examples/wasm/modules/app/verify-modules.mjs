import * as accounts from "@accounts/accounts";
import * as domain from "@accounts/domain";

function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

// The accounts package imports the types of the domain package, and both packages reach the one app binary that PolyGlue loads.
export async function verifyModules(wasm) {
    let early = null;

    try {
        domain.ServiceRegistry.contains(domain.Clock);
    } catch (error) {
        early = error;
    }

    check(["PolyGlueError", "PolyGlueDate", "PolyGlueData", "PolyGlueWeakRef"].every((name) => accounts[name] === domain[name]), "The support classes are the same in every module, so instanceof works across modules");
    check(early instanceof domain.PolyGlueError && early.status === domain.PolyGlueStatus.NotReady && early.message.includes("module domain"), "A call before PolyGlue.load names its module");
    await accounts.PolyGlue.load(wasm);
    check(accounts.PolyGlue.load(wasm) === accounts.PolyGlue.load(wasm), "Loading again returns the same promise");
    await domain.PolyGlue.load(wasm);
    const service = accounts.Accounts.create();
    const clock = service.clock();

    const user = service.find(7n);
    check(user instanceof domain.User && user.id === 7n && user.name === "user 7", "C++ returns a domain user to the accounts module");
    check(service.save(new accounts.Account(new domain.User(1n, "ann"), domain.Role.Member)) === domain.Role.Member, "An account carries a domain user and role to C++");
    check(service.save(new accounts.Account(new domain.User(2n, "annabel"), domain.Role.Member)) === domain.Role.Admin, "C++ answers with a domain role");
    check(clock.now() === 1001n && service.stamp(clock) === 10020n, "A C++ domain clock returned by the accounts module goes back to C++");
    check(service.stamp({ now: () => 5n }) === 50n, "A JavaScript domain clock reaches C++ through the accounts module");

    domain.ServiceRegistry.set(domain.Clock, { now: () => 9n });
    const shared = accounts.ServiceRegistry.get(domain.Clock);
    check(shared.now() === 9n && service.stamp(shared) === 90n, "Both modules reach the same instance and the same service slots");
    domain.ServiceRegistry.clear(domain.Clock);

    const counted = service.visit(new domain.Score(80, 2));
    check(counted instanceof domain.TallyInt32 && counted.value === 80 && counted.visits === 3, "A generic instance the domain module owns crosses through the accounts module");

    const recounted = service.recount(new accounts.TallyAccount(new accounts.Account(new domain.User(3n, "bo"), domain.Role.Admin), 4));
    check(recounted instanceof accounts.TallyAccount && recounted.visits === 5 && recounted.value.owner.name === "bo", "The accounts module creates an instance of the domain module's generic record");

    const owner = new accounts.Account(new domain.User(3n, "bo"), domain.Role.Admin);
    const last = service.latest(new accounts.TallyListAccount([owner], 2));
    check(last instanceof accounts.TallyOptionalAccount && last.visits === 2 && last.value.owner.name === "bo", "Instances over a list and an optional of records cross from JavaScript");
    check(service.latest(new accounts.TallyListAccount([], 0)).value === null, "An empty history has no latest account");

    const relayed = service.relay(new accounts.TallyClock({ now: () => 7n }, 1));
    check(relayed instanceof accounts.TallyClock && relayed.visits === 2 && relayed.value.now() === 7n, "An instance over an interface reference carries a JavaScript clock through C++");

    const sealed = service.seal(new accounts.TallyDataRef(accounts.PolyGlueData.copyOf(new Uint8Array([1, 2, 3])), 1));
    check(sealed.visits === 2 && sealed.value.toBytes().join(",") === "1,2,3", "An instance over a DataRef carries JavaScript bytes through C++");

    // A derived interface of the accounts module inherits a domain interface, and keeps its derived view when it crosses as the domain base.
    const auditClock = service.auditClock();
    check(auditClock.drift() === 7n && service.driftOf(auditClock) === 7n, "A C++ audit clock crosses as the domain clock and keeps its drift");
    const javaScriptAuditClock = { now: () => 40n, drift: () => 3n };
    check(service.driftOf(javaScriptAuditClock) === 3n && service.driftOf({ now: () => 1n }) === -1n, "A JavaScript audit clock keeps its drift when it crosses as the domain clock, and a plain clock has none");
    check(accounts.AuditClock.cast(service.resend(auditClock))?.drift() === 7n && accounts.AuditClock.cast(service.resend({ now: () => 1n })) === null, "A clock returned as the domain base casts back to the audit clock only when it is one");
    domain.ServiceRegistry.set(domain.Clock, javaScriptAuditClock);
    check(service.driftOf(domain.ServiceRegistry.get(domain.Clock)) === 3n && accounts.AuditClock.cast(domain.ServiceRegistry.get(domain.Clock))?.drift() === 3n, "A JavaScript audit clock stored in the domain clock slot keeps its drift");
    domain.ServiceRegistry.set(domain.Clock, auditClock);
    check(service.driftOf(domain.ServiceRegistry.get(domain.Clock)) === 7n, "A C++ audit clock stored in the domain clock slot is the same reference");
    domain.ServiceRegistry.clear(domain.Clock);
    const timer = service.timer();
    check(timer.seconds() === 90 && accounts.CountdownTimer.cast(timer)?.remaining() === 220, "A C++ countdown crosses as the domain timer and casts back");

    // The accounts module names a callback and a weak reference to an interface of the domain module.
    const weakClock = domain.Clock.weaken(auditClock);
    check(service.inspect((code) => code * 2, weakClock) === 510n && service.inspect(null, weakClock) === 500n, "A domain callback and a weak domain clock cross through the accounts module");

    // The operations a derived interface inherits carry the containers, the callback and the stream of the domain module in both directions.
    const users = [new domain.User(1n, "ann"), new domain.User(2n, "bo")];
    const ledger = service.keep({
        entries: (first) => (first === null ? users : [first]),
        totals: (named) => (named.size === 0 ? { ok: false, error: "empty" } : { ok: true, value: [...named.values()] }),
        notify: (notice) => (notice === null ? 0 : notice(4)),
        async *changes() {
            yield* users;
        },
        isSealed: () => true,
    });
    check(ledger instanceof accounts.AuditLedger && ledger instanceof domain.Ledger && ledger.isSealed(), "A JavaScript audit ledger comes back as a reference to a domain ledger");
    check(ledger.entries(null).length === 2 && ledger.entries(users[1])[0].equals(users[1]), "Inherited operations carry an optional user and a list of users");
    check(ledger.totals(new Map([["a", users[0]]])).value[0].name === "ann" && ledger.totals(new Map()).error === "empty", "An inherited operation carries a map and a result");
    check(ledger.notify((code) => code + 1) === 5 && ledger.notify(null) === 0, "An inherited operation carries a domain callback");
    const changes = [];

    for await (const user of ledger.changes()) {
        changes.push(user.name);
    }

    check(changes.join(",") === "ann,bo", "An inherited operation returns a stream of domain users");
}
