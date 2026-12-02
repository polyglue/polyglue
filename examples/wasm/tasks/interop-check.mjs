function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function throws(expected, action, description) {
    try {
        action();
    } catch (error) {
        check(expected(error), `${description}: received ${error}`);
        return;
    }

    throw new Error(description);
}

async function rejects(expected, action, description) {
    try {
        await action();
    } catch (error) {
        check(expected(error), `${description}: received ${error}`);
        return;
    }

    throw new Error(description);
}

// Lets the event loop run once, so pending promise reactions and readiness signals settle.
function turn() {
    return new Promise((resolve) => setTimeout(resolve, 0));
}

// C++ async operations answer with promises: inline completions, completions after a later call, failures and rejected arguments.
async function verifyAsync(api, scheduler) {
    const hasStatus = (status) => (error) => error instanceof api.PolyGlueError && error.status === status;
    check((await scheduler.twice(21n)) === 42n, "C++ doubles the value asynchronously");
    check((await scheduler.describe(new api.Job("build", 3))) === "build:3", "C++ describes the job asynchronously");

    let settled = false;
    const first = scheduler.later(1);
    const second = scheduler.later(2);
    first.then(() => {
        settled = true;
    });
    await turn();
    check(!settled, "A pending C++ operation keeps its promise pending without blocking the event loop");
    check(scheduler.flush() === 2, "C++ completes both pending operations");
    check((await first) === 2 && (await second) === 3, "Each pending operation settles with its own value");

    await rejects(hasStatus(api.PolyGlueStatus.InvalidState), () => scheduler.refuse(), "A failed C++ operation rejects with its status");
    await rejects((error) => error instanceof TypeError || error instanceof RangeError, () => scheduler.twice("two"), "An invalid argument rejects before the operation starts");
}

// C++ awaits the async operations of a JavaScript worker: a resolved value, a PolyGlue failure, an abort and a value of the wrong type.
async function verifyWorker(api, services, scheduler) {
    const hasStatus = (status) => (error) => error instanceof api.PolyGlueError && error.status === status;
    const names = [];
    services.set(api.Worker, {
        async run(job) {
            names.push(job.name);
            await turn();
            return `${job.name} x${job.size}`;
        },
        async check(code) {
            if (code === 1) {
                throw new api.PolyGlueError(api.PolyGlueStatus.InvalidState);
            }

            if (code === 2) {
                const abort = new Error("The work stopped");
                abort.name = "AbortError";
                throw abort;
            }
        },
    });

    try {
        scheduler.dispatch(new api.Job("pack", 2), 1);
        check(names.length === 1 && names[0] === "pack", "C++ starts the JavaScript worker during its call");
        throws(hasStatus(api.PolyGlueStatus.NotReady), () => scheduler.collect(), "The JavaScript work is still pending");
        await turn();
        check(scheduler.collect() === "pack x2", "C++ receives the value of the JavaScript promise");
        check(scheduler.failure() === 9, "A PolyGlue failure of a JavaScript implementation keeps its status");

        scheduler.dispatch(new api.Job("ship", 1), 2);
        await turn();
        check(scheduler.collect() === "ship x1" && scheduler.failure() === 14, "An abort of a JavaScript implementation is a cancellation");

        scheduler.dispatch(new api.Job("done", 1), 0);
        await turn();
        check(scheduler.collect() === "done x1" && scheduler.failure() === 0, "A resolved void promise completes the operation");

        services.set(api.Worker, { run: async () => 7, check: async () => undefined });
        scheduler.dispatch(new api.Job("bad", 1), 0);
        await turn();
        throws(hasStatus(api.PolyGlueStatus.ProviderFailed), () => scheduler.collect(), "A JavaScript result of the wrong type fails the operation");
    } finally {
        services.clear(api.Worker);
    }
}

// JavaScript functions are callbacks for C++, and C++ callbacks reach a JavaScript implementation as functions with their declared lifetimes.
function verifyCallbacks(api, scheduler) {
    const steps = [];
    check(scheduler.count(5, (done, total) => {
        steps.push(`${done}/${total}`);
        return done < 3;
    }) === 2, "C++ stops when the scoped JavaScript callback answers false");
    check(steps.join(",") === "1/5,2/5,3/5", "C++ calls the scoped callback once per step");

    scheduler.keep((done) => done % 2 === 0);
    check(scheduler.fire(4) && !scheduler.fire(3), "C++ keeps a retained JavaScript callback after the call");
    check(scheduler.once((text) => text.toUpperCase(), "hey") === "HEY", "C++ calls a one-shot JavaScript callback");
    throws((error) => error instanceof TypeError, () => scheduler.once("not a function", "hey"), "A callback must be a function");

    let scoped;
    let kept;
    const listener = {
        watch(progress) {
            scoped = progress;
            let accepted = 0;

            while (progress(accepted + 1, 3)) {
                accepted += 1;
            }

            return accepted;
        },
        hold(progress) {
            kept = progress;
        },
    };

    check(scheduler.drive(listener) === 2003, "JavaScript calls the scoped C++ callback during its call");
    throws((error) => error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.StaleHandle, () => scoped(1, 3), "A scoped C++ callback stops working when the call ends");
    check(kept(1, 3) === true && kept(0, 3) === false, "A retained C++ callback works after the call");
    kept.release();
    throws((error) => error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.StaleHandle, () => kept(1, 3), "A released retained callback stops working");
}

// create() opens a new C++ scheduler each time, and shared() always returns the one shared scheduler, whose async operations JavaScript awaits.
async function verifyFactories(api) {
    const shared = api.Scheduler.shared();
    const opened = api.Scheduler.opened();
    check((await api.Scheduler.shared().twice(4n)) === 8n, "The shared scheduler answers an async call");
    check(api.Scheduler.opened() === opened, "shared() returns the scheduler it already opened");

    const created = api.Scheduler.create();
    check(api.Scheduler.opened() === opened + 1, "create() opens a new scheduler");
    check((await created.twice(5n)) === 10n, "A created scheduler answers an async call");
    check((await shared.twice(6n)) === 12n, "The first shared reference still works");
}

// C++ is the first to call the clock, so the generated code creates the JavaScript class the IDL names once, and a failing constructor reports its message.
function verifyCreation(api) {
    check(!api.ServiceRegistry.contains(api.Clock), "Nothing creates the clock before its first call");
    check(api.Setup.readClock() === 1n && api.Setup.readClock() === 1n, "C++ creates the JavaScript clock once");
    check(api.ServiceRegistry.contains(api.Clock), "The created clock fills its service slot");
    check(api.Setup.alarmFailure() === "Creating JsAlarm for tasks.Alarm failed: the alarm has no speaker", "A failing constructor reports its message");
    check(api.Setup.alarmFailure().endsWith("A failed creation is not retried, so set the service in its slot, or fix the implementation and restart the app"), "A failed creation is not retried");
}

export async function verifyInterop(api) {
    verifyCreation(api);
    api.Setup.install();
    const scheduler = api.ServiceRegistry.get(api.Scheduler);

    try {
        await verifyAsync(api, scheduler);
        await verifyWorker(api, api.ServiceRegistry, scheduler);
        verifyCallbacks(api, scheduler);
        await verifyFactories(api);
    } finally {
        api.ServiceRegistry.clear(api.Scheduler);
    }
}
