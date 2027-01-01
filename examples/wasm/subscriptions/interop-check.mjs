function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function same(left, right) {
    return left.length === right.length && left.every((value, index) => value === right[index]);
}

// The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
export async function verifyInterop(api) {
    const monitor = api.BatteryMonitor.create();
    const first = [];
    const second = [];
    monitor.setListener((level) => first.push(level));
    check(monitor.report(10) === 1, "The slot reaches the first listener");
    monitor.setListener((level) => second.push(level));
    check(monitor.report(20) === 1, "The slot reaches only the second listener");
    check(same(first, [10]) && same(second, [20]), "Each listener received its level");
    monitor.setListener(null);
    monitor.setListener(null);
    check(monitor.report(30) === 0, "A cleared slot reaches nobody");

    const alpha = [];
    const beta = [];
    const one = monitor.subscribe((level) => alpha.push(level));
    const two = monitor.subscribe((level) => beta.push(level));
    check(monitor.report(40) === 2, "Both subscriptions receive a level");
    one.cancel();
    one.cancel();
    check(!one.active() && two.active(), "Cancelling one subscription leaves the other");
    check(monitor.report(50) === 1, "Only the active subscription receives a level");
    check(same(alpha, [40]) && same(beta, [40, 50]), "Each subscription received its levels");

    monitor.close();
    check(!two.active(), "Closing the monitor ends its subscriptions");
    check(monitor.report(60) === 0 && same(beta, [40, 50]), "A closed monitor reaches nobody");
    api.PolyGlue.release(one);
    api.PolyGlue.release(two);
    api.PolyGlue.release(monitor);
    await deliverEveryLevel(api);
    await measureInOrder(api);
    await askEveryCheck(api);
}

// Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
function slowListener(refuses = false) {
    let busy = false;
    const listener = {
        levels: [],
        overlapped: false,
        async receive(level) {
            listener.overlapped ||= busy;
            busy = true;
            await new Promise((resolve) => setTimeout(resolve, 2));
            listener.levels.push(level);
            busy = false;

            if (refuses) {
                throw new Error("The listener is full");
            }
        },
    };
    return listener;
}

// The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
async function deliverEveryLevel(api) {
    const feed = api.LevelFeed.create(8);
    const slot = slowListener();
    const other = slowListener();
    await feed.setListener(slot);
    const subscription = await feed.subscribe(other);

    const counts = await Promise.all([feed.publish(1), feed.publish(2), feed.publish(3)]);
    check(same(counts, [2, 2, 2]), "Every level reaches both listeners");
    check(same(slot.levels, [1, 2, 3]) && same(other.levels, [1, 2, 3]), "Every listener receives every level in order");
    check(!slot.overlapped && !other.overlapped, "A listener has one level at a time");

    const refusing = slowListener(true);
    await feed.setListener(refusing);
    const status = await feed.publish(4).then(
        () => null,
        (error) => error.status,
    );
    check(status === api.PolyGlueStatus.ProviderFailed, "The publisher hears about a listener that failed");
    check(same(refusing.levels, [4]) && other.levels.at(-1) === 4, "The other listeners still receive the level");

    await feed.setListener(null);
    await subscription.cancel();
    await subscription.cancel();
    check(!subscription.active() && (await feed.publish(5)) === 0, "Nobody listens any more");
    check(slot.levels.length === 3, "A replaced listener receives nothing more");
    await feed.close();
    api.PolyGlue.release(subscription);
    api.PolyGlue.release(feed);
}

// The meter asks a function about the next level only after the promise of the one before it settled.
async function measureInOrder(api) {
    const meter = api.LevelMeter.create();
    const listener = slowListener();
    const safe = await meter.measure(5, async (level) => {
        await listener.receive(level);
        return level <= 3;
    });
    check(safe === 3, "The meter counts the safe levels");
    check(same(listener.levels, [1, 2, 3, 4, 5]) && !listener.overlapped, "The meter waits for each answer");

    const status = await meter
        .measure(1, async () => {
            throw new Error("The sensor is offline");
        })
        .then(
            () => null,
            (error) => error.status,
        );
    check(status === api.PolyGlueStatus.ProviderFailed, "The caller hears about a check that failed");
    api.PolyGlue.release(meter);
}

// Every place that holds a check asks it, and JavaScript asks the ones that C++ hands over.
async function askEveryCheck(api) {
    check(api.LevelUnit.PERCENT === "%" && api.LevelUnit.MILLI_VOLT === 'mV "raw"' && api.LevelMark.UNKNOWN === -1 && api.LevelMark.PERCENT === -100n, "A name holds plain values");
    check(api.LevelMark.STRICT && api.LevelMark.STEP === Math.fround(0.1) && api.LevelAuditor.FIRST_LEVEL === 1 && api.LevelMeter.LAST_LEVEL === 100, "Every interface can hold constants");
    const meter = api.LevelMeter.create();
    const safe = async () => true;
    const unsafe = async () => false;
    meter.begin(1, async (level) => {
        await new Promise((resolve) => setTimeout(resolve, 2));
        return level === 1;
    });
    check(await meter.outcome(), "The check of an ended call still answers");
    meter.keep(safe);
    check(await meter.recheck(1), "The meter keeps the check");
    meter.keep(null);
    check(!(await meter.recheck(1)), "The meter dropped the check");
    check((await meter.annotate(7, async (level, unit) => `${level}${unit}`)) === "7%", "An async callback labels a level later");

    const limit = meter.limit(2);
    check((await limit(2)) && !(await limit(3)), "JavaScript asks a returned check");
    check((await meter.measure(5, limit)) === 2, "A returned check crosses back");
    check(await meter.apply(new api.LevelRule("backup", unsafe, { backup: safe })), "A rule asks its backup");
    check(!(await meter.apply(new api.LevelRule("strict", unsafe))), "A rule works without a backup");
    check((await meter.tally([safe, unsafe, limit])) === 2, "A list holds checks");
    // The auditor finds a check right when it accepts the first level and refuses the second.
    const auditor = {
        async audit(ask) {
            return (await ask(1)) && !(await ask(2));
        },
    };
    check(await meter.inspect(auditor, 1), "An implementation asks the check it receives");
    const exchanged = await meter.exchange(async (received, ask) => {
        const first = await received.audit(ask);
        return async (level) => first && level === 2;
    });
    check(exchanged, "An async callback receives and returns references");
    api.PolyGlue.release(limit);
    api.PolyGlue.release(meter);
}
