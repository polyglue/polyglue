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
async function verifyAsync(api, postOffice) {
    const hasStatus = (status) => (error) => error instanceof api.PolyGlueError && error.status === status;
    check((await postOffice.twice(21n)) === 42n, "C++ doubles the value asynchronously");
    check((await postOffice.describe(new api.Parcel("build", 3))) === "build:3", "C++ describes the parcel asynchronously");

    let settled = false;
    const first = postOffice.later(1);
    const second = postOffice.later(2);
    first.then(() => {
        settled = true;
    });
    await turn();
    check(!settled, "A pending C++ operation keeps its promise pending without blocking the event loop");
    check(postOffice.flush() === 2, "C++ completes both pending operations");
    check((await first) === 2 && (await second) === 3, "Each pending operation settles with its own value");

    await rejects((error) => hasStatus(api.PolyGlueStatus.InvalidState)(error) && error.details?.message === "The post office is closed" && error.details?.operation === "tasks.PostOffice.refuse", () => postOffice.refuse(), "A failed C++ operation rejects with its status and message");
    await rejects((error) => error instanceof TypeError || error instanceof RangeError, () => postOffice.twice("two"), "An invalid argument rejects before the operation starts");
}

// C++ awaits the async operations of a JavaScript courier: a resolved value, a PolyGlue failure, an abort and a value of the wrong type.
async function verifyCourier(api, services, postOffice) {
    const hasStatus = (status) => (error) => error instanceof api.PolyGlueError && error.status === status;
    const names = [];
    services.set(api.Courier, {
        async deliver(parcel) {
            names.push(parcel.name);
            await turn();
            return `${parcel.name} x${parcel.size}`;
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
        postOffice.send(new api.Parcel("pack", 2), 1);
        check(names.length === 1 && names[0] === "pack", "C++ starts the JavaScript courier during its call");
        throws(hasStatus(api.PolyGlueStatus.NotReady), () => postOffice.collect(), "The JavaScript work is still pending");
        await turn();
        check(postOffice.collect() === "pack x2", "C++ receives the value of the JavaScript promise");
        check(postOffice.failure() === 9, "A PolyGlue failure of a JavaScript implementation keeps its status");

        postOffice.send(new api.Parcel("ship", 1), 2);
        await turn();
        check(postOffice.collect() === "ship x1" && postOffice.failure() === 14, "An abort of a JavaScript implementation is a cancellation");

        postOffice.send(new api.Parcel("done", 1), 0);
        await turn();
        check(postOffice.collect() === "done x1" && postOffice.failure() === 0, "A resolved void promise completes the operation");

        services.set(api.Courier, { deliver: async () => 7, check: async () => undefined });
        postOffice.send(new api.Parcel("bad", 1), 0);
        await turn();
        throws((error) => hasStatus(api.PolyGlueStatus.ProviderFailed)(error) && error.details?.message === "PolyGlue status invalidDescriptor", () => postOffice.collect(), "A JavaScript result of the wrong type fails the operation and says why");
    } finally {
        services.clear(api.Courier);
    }
}

// A JavaScript courier passed as a reference runs its async operations for C++, and the same courier returned by C++ still answers them.
async function verifyCourierReference(api, postOffice) {
    const courier = { deliver: async (parcel) => `${parcel.name} by hand`, check: async () => undefined };
    postOffice.dispatch(courier, new api.Parcel("note", 1));
    await turn();
    check(postOffice.collect() === "note by hand", "C++ awaits a JavaScript courier passed as a reference");
    check((await postOffice.forward(courier).deliver(new api.Parcel("card", 1))) === "card by hand", "A JavaScript courier returned by C++ still answers its async operations");
}

// An async JavaScript implementation keeps the DataRef C++ passes and resolves with a new one, and an async C++ operation takes and returns a DataRef.
async function verifyDevelop(api, postOffice) {
    let kept = null;
    const lab = {
        async develop(photo) {
            kept = photo;
            await turn();
            return api.PolyGlueData.copyOf(photo.toBytes().map((byte) => byte + 1));
        },
        welcome: async () => [],
        mount: async () => null,
    };
    postOffice.order(lab);
    await turn();
    await turn();
    check(postOffice.developed() === "67" && kept.toBytes().join(",") === "5,6", "An async JavaScript implementation keeps the DataRef it receives and returns a new one");

    const developed = await postOffice.develop(api.PolyGlueData.copyOf(new Uint8Array([1, 2, 3])));
    check(developed.toBytes().join(",") === "2,3", "An async C++ operation takes and returns a DataRef");
}

// Customers cross inside the list, record and optional values of async operations in both directions.
async function verifyVisits(api, postOffice) {
    const first = { watch: () => 1, hold: () => undefined };
    const second = { watch: () => 2, hold: () => undefined };
    const last = await postOffice.greet([new api.Visit(first, "a"), new api.Visit(second, "b")]);
    check(last.note === "b" && last.customer.watch(() => true) === 2 && (await postOffice.greet([])) === null, "Customers cross inside the list and optional of an async operation");

    const lab = { develop: async (photo) => photo, welcome: async (visit) => [visit.customer, second], mount: async () => null };
    postOffice.host(lab, { watch: (progress) => (progress(1, 2) && !progress(2, 2) ? 1 : 0), hold: () => undefined });
    await turn();
    await turn();
    check(postOffice.welcomed() === 21, "C++ awaits a JavaScript async operation that takes a visit and returns customers");
}

// Shared photos cross inside the list, record and optional values of async operations in both directions, and a JavaScript lab keeps the ones it receives.
async function verifyProofs(api, postOffice) {
    const proofs = await postOffice.album(new api.Proof(api.PolyGlueData.copyOf(new Uint8Array([4, 5, 6])), "noon"));
    check(proofs.length === 2 && proofs[1].caption === "noon copy" && proofs[0].photo.toBytes().join(",") === "4,5,6" && proofs[1].photo.toBytes().join(",") === "5,6", "An async C++ operation takes and returns DataRef values inside records and lists");

    let kept = [];
    let print = null;
    const lab = {
        develop: async (photo) => photo,
        welcome: async () => [],
        async mount(received) {
            kept = received.map((proof) => proof.photo);
            await turn();
            const last = received[received.length - 1];
            print = api.PolyGlueData.copyOf(last.photo.toBytes());
            return new api.Proof(print, `${last.caption} mounted`);
        },
    };
    postOffice.mountWith(lab);
    await turn();
    await turn();

    const steps = [];
    const tally = postOffice.tally(4, (done) => {
        steps.push(done);
        return done < 3;
    });
    check(postOffice.settle() === 2 && (await tally) === 2 && steps.join(",") === "1,2,3", "C++ calls a JavaScript function after the call that started its async operation returned");

    let late = null;
    postOffice.traceWith({
        stamp: () => "",
        tagger: (prefix) => (text) => prefix + text,
        relabel: (text, label) => (label === null ? text : label(text)),
        survey: () => 0,
        brand: () => "",
        async trace(count, progress) {
            late = progress;
            let done = 0;

            while (done < count && progress(done + 1, count)) {
                await turn();
                done++;
            }

            return done;
        },
    });
    await turn();
    await turn();
    check(postOffice.traced() === "1:12", "A JavaScript implementation calls the C++ callback of its async operation between awaits");
    const pacing = await postOffice.pacing(2);
    check(pacing(1, 3) && !pacing(2, 3), "JavaScript owns the progress callback an async C++ operation completes with");
    check((await postOffice.name((text) => `<${text}>`, "note")) === "<note>", "C++ calls a one-shot JavaScript function once in an async operation");
    check((await postOffice.probe(3, null)) === -1 && (await postOffice.probe(3, (done) => done !== 2)) === 2, "An async C++ operation calls an optional JavaScript function");
    check((await postOffice.post(new api.Envelope("js", (text) => `${text}!`))) === "a!" && postOffice.reseal("z") === "z!", "C++ keeps a JavaScript label inside an envelope an async operation passed");
    postOffice.awaitWith({
        async pacing(step) {
            await turn();
            return (done, total) => done + step <= total;
        },
        async nameLater(label, text) {
            await turn();
            return label(text);
        },
        async probe(count, progress) {
            await turn();
            return progress === null ? -1 : Array.from({ length: count }, (_, index) => index + 1).filter((done) => progress(done, count)).length;
        },
        async lineup(prefixes) {
            await turn();
            return prefixes.map((prefix) => (text) => prefix + text);
        },
    });
    await turn();
    await turn();
    check(postOffice.awaited() === "pacing,lineup,<file>,-1,2", "C++ owns the JavaScript functions async JavaScript operations complete with and lends them plain and optional C++ callbacks");
    let inspected = null;
    check(postOffice.inspect((stamp) => {
        inspected = stamp;
        return stamp.mark();
    }) === "paid" && inspected.mark() === "paid", "A JavaScript function receives a C++ stamp and keeps it after the call");
    check(postOffice.carve((text) => ({ mark: () => `${text}?` })) === "void?", "C++ reads the JavaScript stamp a JavaScript function returns");
    check(postOffice.stampWith({ trace: async () => 0, stamp: (carve) => carve("late").mark(), tagger: () => (text) => text, relabel: (text) => text, survey: () => 0, brand: () => "" }) === "late!", "A JavaScript implementation reads the stamp a C++ lambda returns");
    check(postOffice.taggedWith({ trace: async () => 0, stamp: () => "", tagger: (prefix) => (text) => prefix + text, relabel: (text) => text, survey: () => 0, brand: () => "" }) === "#a#b", "C++ calls the label a JavaScript implementation returns after the call");
    check(postOffice.relabeledWith({ trace: async () => 0, stamp: () => "", tagger: () => (text) => text, relabel: (text, label) => (label === null ? text : label(text)), survey: () => 0, brand: () => "" }) === "a,[b]", "A JavaScript implementation takes an absent and a present optional C++ label");
    check(postOffice.surveyedWith({ trace: async () => 0, stamp: () => "", tagger: () => (text) => text, relabel: (text) => text, survey: (count, survey) => survey(count, (done) => done % 2 === 1), brand: (brand) => brand("<")("x") }) === "2,<x", "A JavaScript implementation calls C++ callbacks that take and return JavaScript functions");
    check(postOffice.survey(4, (count, progress) => Array.from({ length: count }, (_, index) => index + 1).filter((done) => progress(done, count)).length) === 3, "A JavaScript function receives a C++ progress callback and calls it");
    check(postOffice.brand((prefix) => (text) => prefix + text) === "#a#b", "C++ calls the label a JavaScript function returns");
    check(postOffice.seal(new api.Envelope("js", (text) => `${text}!`)) === "a!" && postOffice.reseal("z") === "z!", "C++ keeps a JavaScript label inside an envelope after the call");
    const envelope = postOffice.envelope("#");
    check(envelope.label("x") === "#x" && envelope.spare("y") === "y?", "JavaScript calls the C++ labels inside a returned envelope");
    check(postOffice.stack([(text) => `1${text}`, (text) => `2${text}`]) === "1x2x", "C++ calls a list of JavaScript labels");
    const labels = postOffice.labels(["a", "b"]);
    check(labels.length === 2 && labels[0]("x") === "ax" && labels[1]("x") === "bx", "JavaScript calls a returned list of C++ labels");
    const attempted = postOffice.attempt("t");
    check(attempted.ok && attempted.value("x") === "tx" && !postOffice.attempt("").ok, "JavaScript calls a C++ label inside a result");
    let sealed = null;
    const sealer = {
        envelope: (prefix) => new api.Envelope("js", (text) => prefix + text, { spare: (text) => `${text}?` }),
        seal: (kept) => {
            sealed = kept;
            return kept.label("w");
        },
        reseal: (text) => (sealed === null ? "" : sealed.label(text)),
        labels: (prefixes) => prefixes.map((prefix) => (text) => prefix + text),
        attempt: (prefix) => (prefix.length > 0 ? { ok: true, value: (text) => prefix + text } : { ok: false, error: api.Refusal.Closed }),
        markOf: (prefix) => api.Mark.Named((text) => prefix + text),
        mark: (mark) => (mark.tag === "Named" ? mark.value("t") : ""),
        boards: (prefixes) => new Map(prefixes.map((prefix) => [prefix, (text) => prefix + text])),
        board: (labels) => [...labels.keys()].sort().map((key) => labels.get(key)("k")).join(""),
    };
    check(postOffice.sealedWith(sealer) === "jxy?axbxtxw!z!-", "C++ and a JavaScript implementation exchange labels inside records, lists and results");
    check(postOffice.markedWith(sealer) === "vxt#mxnxk1k2", "C++ and a JavaScript implementation exchange labels inside variants and maps");
    check(postOffice.mark(api.Mark.Plain("p")) === "p" && postOffice.mark(api.Mark.Spare(null)) === "-" && postOffice.mark(api.Mark.Many([(text) => `1${text}`, (text) => `2${text}`])) === "1x2x", "C++ reads JavaScript labels in variant cases");
    check(postOffice.mark(api.Mark.Named((text) => `${text}!`)) === "a!" && postOffice.remark("z") === "z!", "C++ keeps a JavaScript label inside a variant after the call");
    const markOf = postOffice.markOf("#");
    check(markOf.tag === "Named" && markOf.value("x") === "#x", "JavaScript calls the C++ label inside a returned variant");
    check(postOffice.board(new Map([["b", (text) => `${text}2`], ["a", (text) => `${text}1`]])) === "a1b2", "C++ calls a map of JavaScript labels");
    const boards = postOffice.boards(["m", "n"]);
    check(boards.size === 2 && boards.get("m")("x") === "mx" && boards.get("n")("x") === "nx", "JavaScript calls a returned map of C++ labels");
    check(postOffice.maybe(3, null) === -1 && postOffice.maybe(3, (done) => done !== 2) === 2, "JavaScript passes an absent and a present optional progress callback");
    const pace = postOffice.pacer(2);
    check(pace(1, 3) && !pace(2, 3), "JavaScript calls the progress callback C++ returns after the call");
    throws((error) => error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.StaleHandle, () => late(9, 9), "The C++ callback of an async operation is stale once the operation settles");
    check(postOffice.mounted() === "dusk mounted:89" && kept.length === 2 && kept[1].toBytes().join(",") === "8,9", "An async JavaScript implementation receives DataRef values inside records and lists and returns one inside an optional record");

    // A PolyGlueData is writable only while it is the sole owner of its bytes, so the write proves the glue released the owner the lab transferred inside its result.
    print.write(new Uint8Array([1, 2]));
    check(print.toBytes().join(",") === "1,2", "The glue keeps no owner of a DataRef an async JavaScript implementation returns inside a record");
}

// JavaScript functions are callbacks for C++, and C++ callbacks reach a JavaScript implementation as functions with their declared lifetimes.
function verifyCallbacks(api, postOffice) {
    const steps = [];
    check(postOffice.count(5, (done, total) => {
        steps.push(`${done}/${total}`);
        return done < 3;
    }) === 2, "C++ stops when the scoped JavaScript callback answers false");
    check(steps.join(",") === "1/5,2/5,3/5", "C++ calls the scoped callback once per step");
    check(postOffice.count(3, () => postOffice.count(2, () => true) === 2) === 3, "A JavaScript function calls C++ again with a function of its own");

    postOffice.keep((done) => done % 2 === 0);
    check(postOffice.fire(4) && !postOffice.fire(3), "C++ keeps a retained JavaScript callback after the call");
    check(postOffice.once((text) => text.toUpperCase(), "hey") === "HEY", "C++ calls a one-shot JavaScript callback");
    throws((error) => error instanceof TypeError, () => postOffice.once("not a function", "hey"), "A callback must be a function");

    let scoped;
    let kept;
    const customer = {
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

    check(postOffice.serve(customer) === 2003, "JavaScript calls the scoped C++ callback during its call");
    throws((error) => error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.StaleHandle, () => scoped(1, 3), "A scoped C++ callback stops working when the call ends");
    check(kept(1, 3) === true && kept(0, 3) === false, "A retained C++ callback works after the call");
    kept.release();
    throws((error) => error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.StaleHandle, () => kept(1, 3), "A released retained callback stops working");
}

// create() opens a new C++ post office each time, and shared() always returns the one shared post office, whose async operations JavaScript awaits.
async function verifyFactories(api) {
    const shared = api.PostOffice.shared();
    const opened = api.PostOffice.opened();
    check((await api.PostOffice.shared().twice(4n)) === 8n, "The shared post office answers an async call");
    check(api.PostOffice.opened() === opened, "shared() returns the post office it already opened");

    const created = api.PostOffice.create();
    check(api.PostOffice.opened() === opened + 1, "create() opens a new post office");
    check((await created.twice(5n)) === 10n, "A created post office answers an async call");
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

// A C++ object that still holds a JavaScript function keeps the close pending, and JavaScript calls nothing meanwhile.
function verifyPendingClose(api) {
    const hasStatus = (status) => (error) => error instanceof api.PolyGlueError && error.status === status;
    const closedAttachment = hasStatus(api.PolyGlueStatus.ClosedAttachment);
    const postOffice = api.PostOffice.create();
    const pace = postOffice.pacer(2);
    postOffice.keep(() => true);
    check(pace(2, 4) && postOffice.fire(1), "Both callbacks work while JavaScript is attached");
    throws(hasStatus(api.PolyGlueStatus.DrainPending), () => api.PolyGlue.close(), "A close waits for the C++ object that holds a JavaScript function");
    throws(closedAttachment, () => pace(2, 4), "A callback of a closing JavaScript fails with ClosedAttachment");
    throws(closedAttachment, () => postOffice.fire(1), "A proxy of a closing JavaScript fails with ClosedAttachment");
    postOffice.release();
    api.PolyGlue.close();
    throws(closedAttachment, () => pace(2, 4), "A callback of a closed JavaScript fails with ClosedAttachment");
}

export async function verifyInterop(api) {
    verifyCreation(api);
    verifyPendingClose(api);
    const postOffice = api.PostOffice.shared();
    await verifyAsync(api, postOffice);
    await verifyCourier(api, api.ServiceRegistry, postOffice);
    await verifyCourierReference(api, postOffice);
    await verifyDevelop(api, postOffice);
    await verifyVisits(api, postOffice);
    await verifyProofs(api, postOffice);
    verifyCallbacks(api, postOffice);
    await verifyFactories(api);
}
