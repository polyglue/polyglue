let currentScenario = "";
let currentPoint = -1;

function check(result, description) {
    if (!result) {
        throw new Error(`${currentScenario}: allocation point ${currentPoint} failed the check: ${description}`);
    }
}

function entry(api) {
    return new api.Entry("rent", 1200n, api.Kind.Withdrawal, new Uint8Array([0, 255, 128]), ["home", "monthly"], { memo: "\u00e9 paid" });
}

function scenarios(api) {
    return [
        ["store a record", (vault) => {
            const stored = vault.store(entry(api));
            check(stored.label === "main: rent", "the stored label");
            check(stored.receipt.join() === "0,255,128", "the stored receipt");
            check(stored.tags.join() === "home,monthly,kept", "the stored tags");
            check(stored.memo === "\u00e9 paid", "the stored memo");
        }],
        ["list labels", (vault) => check(vault.labels("home ").join() === "home rent,home food", "the labels")],
        ["sum a list of records", (vault) => {
            const sums = vault.totals([entry(api), entry(api), new api.Entry("food", 300n, api.Kind.Withdrawal, new Uint8Array(), [])]);
            check(sums.size === 2 && sums.get("rent") === 2400n && sums.get("food") === 300n, "the totals");
        }],
        ["find an optional record", (vault) => {
            const found = vault.find("rent");
            check(found !== null && found.memo === "monthly", "the found entry");
            check(vault.find(null) === null, "the missing entry");
        }],
        ["return a business result", (vault) => {
            const allowed = vault.withdraw(40n);
            check(allowed.ok && allowed.value === 60n, "the allowed withdrawal");
            const refused = vault.withdraw(400n);
            check(!refused.ok && refused.error === api.Refusal.Overdrawn, "the refused withdrawal");
        }],
        ["call back the caller", (vault) => check(vault.review((audited) => `audited ${audited.label} ${audited.tags.length}`) === "audited coffee 2", "the audit line")],
        ["return an interface", (vault) => {
            const branch = vault.branch("north");

            try {
                check(branch.labels("").join() === "rent,food", "the branch labels");
                check(branch.store(entry(api)).label === "main/north: rent", "the branch label");
            } finally {
                api.PolyGlue.release(branch);
            }
        }],
        ["return nested interfaces", (vault) => {
            const offices = vault.offices(["north", "south"]);

            try {
                check([...offices.keys()].join() === "north,south", "the offices");
                check(offices.get("south").vaults.map((kept) => kept.store(entry(api)).label).join() === "main/south/front: rent,main/south/back: rent", "the vaults of an office");
            } finally {
                for (const office of offices.values()) {
                    for (const kept of office.vaults) {
                        api.PolyGlue.release(kept);
                    }
                }
            }
        }],
    ];
}

// Fails every C++ allocation of the WebAssembly instance in turn, from the JavaScript proxy through the generated WASM bridge into the C++ vault and back into a JavaScript callback. Each call must either return the exact result or throw a typed PolyGlueError, and must leave no allocation behind.
function sweep(api, wasm, vault, name, call) {
    currentScenario = name;

    // A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
    currentPoint = -1;
    call(vault);

    for (let point = 0; ; ++point) {
        currentPoint = point;
        const baseline = wasm._vault_faults_live();
        let completed = false;
        wasm._vault_faults_arm(point);

        try {
            call(vault);
            completed = true;
        } catch (error) {
            check(error instanceof api.PolyGlueError, `a typed error, not ${error}`);
            check(error.status === api.PolyGlueStatus.ResourceExhausted || error.status === api.PolyGlueStatus.ProviderFailed, `the error status ${error.status}`);
        }

        const fired = wasm._vault_faults_disarm() !== 0;
        check(wasm._vault_faults_live() === baseline, `the live allocations, ${wasm._vault_faults_live() - baseline} left`);

        if (!fired) {
            check(completed, "the call without an injected failure");
            return point;
        }
    }
}

export async function verifyInterop(api, wasm) {
    wasm._vault_faults_install();
    const vault = api.ServiceRegistry.get(api.Vault);
    const all = scenarios(api);
    let points = 0;

    for (const [name, call] of all) {
        const reached = sweep(api, wasm, vault, name, call);
        check(reached > 0, "an allocation point");
        console.log(`${name.padEnd(26)} ${reached} allocation points`);
        points += reached;
    }

    api.PolyGlue.release(vault);
    wasm._vault_faults_clear();
    console.log(`Generated WASM bridge fault sweep passed: ${all.length} calls, ${points} injected failures`);
}
