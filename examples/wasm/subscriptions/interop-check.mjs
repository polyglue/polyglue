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
    one.release();
    two.release();
    monitor.release();
}
