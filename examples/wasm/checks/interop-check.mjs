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

function sameItems(left, right) {
    return left.length === right.length && left.every((item, index) => Object.is(item, right[index]));
}

// The constants are exact, frozen values: int64 extremes stay BigInt, float bits and -0 are kept and lists cannot be changed.
function verifyConstants(api) {
    check(api.SMALLEST === -9223372036854775808n && api.LARGEST === 18446744073709551615n, "int64 constants differ");
    check(api.RATIO === Math.fround(0.1) && Object.is(api.NEGATIVE_ZERO, -0), "float constants differ");
    check(api.GREETING === "olá" && api.ENABLED === true, "text and bool constants differ");
    check(api.DEFAULT_AVAILABILITY === api.Availability.Auto && api.WRITE_SHARING === api.Sharing.Write, "enum and flags constants differ");
    check(sameItems(api.NAMES, ["a", "b"]) && sameItems(api.SAMPLES, [1, -2, 3]) && sameItems(api.AVAILABILITIES, [api.Availability.On, api.Availability.Off]), "collection constants differ");
    check([api.NAMES, api.SAMPLES, api.AVAILABILITIES].every(Object.isFrozen), "collection constants must be frozen");
    check(sameItems(api.SIGNATURE, [80, 0, 255]) && sameItems(api.HEADER, [0, 255]) && Object.isFrozen(api.SIGNATURE), "bytes constants differ");
    check(api.RETRIES === 3 && api.SILENCE === null && api.FLOOR === -9223372036854775808n, "optional constants differ");
    throws((error) => error instanceof TypeError, () => api.NAMES.push("c"), "a constant list must not change");
}

// JavaScript calls the C++ account, so enum and flags lists and business results cross from C++.
function verifyNativeAccount(api, account) {
    const { Sharing, Denial, Failure, Availability, PolyGlueError, PolyGlueStatus } = api;
    check(sameItems(account.availabilities([Availability.On, Availability.Auto]), [Availability.Auto, Availability.On]), "enum list differs");
    check(sameItems(account.sharing([Sharing.Read, Sharing.Remote]), [Sharing.Read, Sharing.Remote]), "flags list differs");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => account.availabilities([Availability.On, 5]), "an undeclared enum element must be rejected");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => account.sharing([4]), "an undeclared flags bit must be rejected");

    const accepted = account.login("ana");
    const denied = account.login("bob");
    check(accepted.ok === true && accepted.value === 42 && Object.isFrozen(accepted), "a success result differs");
    check(denied.ok === false && denied.error === Denial.Locked, "a business error must arrive as a failure result, not an exception");

    const empty = account.reset("");
    const reset = account.reset("ana");
    check(empty.ok === false && empty.error instanceof Failure && empty.error.code === 7 && empty.error.detail === "empty user", "a record error differs");
    check(reset.ok === true && !("value" in reset), "a void success differs");
}

// C++ calls a JavaScript account, so the same values cross from JavaScript, and a malformed result is a runtime error, never a business error.
function verifyJavaScriptAccount(api) {
    const { Denial, Failure, PolyGlueError, PolyGlueStatus } = api;
    const { Account } = api;
    const account = {
        availabilities: (input) => input.slice().reverse(),
        sharing: (input) => input,
        login: (user) => (user === "ana" ? { ok: true, value: 42 } : { ok: false, error: Denial.Expired }),
        reset: (user) => (user === "" ? { ok: false, error: new Failure(9, "no user") } : { ok: true }),
    };
    check(Account.verify(account) === 6, "C++ must accept the JavaScript account");

    const malformed = { ...account, login: () => ({ ok: "yes" }) };
    throws((error) => error instanceof PolyGlueError && error.status !== PolyGlueStatus.Ok, () => Account.verify(malformed), "a malformed result must fail as a runtime error");

    const unknown = { ...account, availabilities: () => [5] };
    throws((error) => error instanceof PolyGlueError, () => Account.verify(unknown), "an undeclared enum element from JavaScript must fail");
}

function floorDivide(dividend, divisor) {
    const quotient = dividend / divisor;
    return dividend % divisor !== 0n && dividend < 0n !== divisor < 0n ? quotient - 1n : quotient;
}

function grow(api, shape) {
    const { Failure, Shape } = api;

    switch (shape.tag) {
        case "Circle":
            return Shape.Circle(shape.value * 2);
        case "Label":
            return Shape.Label(`${shape.value}!`);
        case "Badge":
            return Shape.Badge(new Failure(shape.value.code + 1, shape.value.detail));
        default:
            return Shape.Circle(1);
    }
}

// JavaScript calls the C++ planner, so dates, timestamps, durations and variants cross from C++, and malformed values fail at the boundary.
function verifyNativePlanner(api, planner) {
    const { Event, Failure, Holder, PolyGlueDate, PolyGlueError, PolyGlueTimestamp, Shape } = api;
    const leap = new PolyGlueDate(2000, 2, 29);
    const next = planner.next(new Event("launch", leap, -1n, -3n, Shape.Label("go")));
    const low = "00000000-0000-4000-8000-0000000000ff";
    const high = "ff000000-0000-4000-8000-000000000001";
    const reversed = planner.reverse(new api.Agenda([leap, new PolyGlueDate(9999, 12, 31)], [-(2n ** 63n), 1n], [-7n], [low, high, low], [new Set(["oak"]), new Set()], [new Map([["oak", 2]]), new Map()]));
    check(reversed.days.map((day) => day.toString()).join() === "9999-12-31,2000-02-29" && reversed.starts.join() === `1,${-(2n ** 63n)}` && reversed.lengths.join() === "-7", "lists of dates, instants and durations keep every value in order");
    check(reversed.ids.join() === [low, high, low].join() && sameSet(reversed.groups[0], []) && sameSet(reversed.groups[1], ["oak"]) && reversed.tables[0].size === 0 && reversed.tables[1].get("oak") === 2, "lists of uuid values, sets and maps keep each element");
    throws((error) => error instanceof TypeError, () => planner.reverse(new api.Agenda([new Date(0)], [], [], [], [], [])), "a JavaScript Date in a list of dates must be rejected");
    check(next.day.toString() === "2000-03-01" && next.day instanceof PolyGlueDate, "a date differs");
    check(next.at === 0n && next.length === -6n, "a timestamp or duration differs");
    check(next.shape.tag === "Label" && next.shape.value === "go!" && Object.isFrozen(next.shape), "a variant differs");
    check(next.previous !== null && next.previous.tag === "Label" && next.previous.value === "go", "an optional variant differs");
    check(planner.shift(leap, -1n, 1500n) === 951782400000000n, "a negative instant must stay exact");
    check(planner.shift(PolyGlueDate.fromEpochDays(0), 2n ** 60n, -1n) === 2n ** 60n - 1n, "a timestamp beyond the safe integer range must stay exact");

    const badge = planner.grow(Shape.Badge(new Failure(1, "x")));
    check(badge.tag === "Badge" && badge.value instanceof Failure && badge.value.code === 2, "a record payload differs");
    check(planner.grow(Shape.Point()).tag === "Circle" && planner.grow(Shape.Point()).value === 1, "an empty case differs");
    check(planner.grow({ tag: "Circle", value: 2 }).value === 4, "a plain tagged object is a variant");

    throws((error) => error instanceof TypeError, () => planner.grow({ tag: "Square", value: 1 }), "an unknown case must be rejected");
    throws((error) => error instanceof TypeError, () => Shape.Circle("wide"), "a wrong payload must be rejected");
    throws((error) => error instanceof TypeError, () => planner.shift(new Date(0), 0n, 0n), "a JavaScript Date is not a calendar date");
    throws((error) => error instanceof RangeError, () => new PolyGlueDate(1900, 2, 29), "1900 is not a leap year");
    throws((error) => error instanceof PolyGlueError, () => planner.next(new Event("end", new PolyGlueDate(9999, 12, 31), 0n, 0n, Shape.Point())), "a date after 9999-12-31 from C++ must fail");

    const kept = planner.keep(Holder.Owner(javaScriptPlanner(api)));
    check(kept.tag === "Owner" && kept.value.grow(Shape.Point()).tag === "Circle", "a JavaScript planner must come back inside a variant");

    check(planner.keep(Holder.Empty()).tag === "Empty", "an empty holder differs");

    check(PolyGlueTimestamp.toDate(-1000n).toISOString() === "1969-12-31T23:59:59.999Z" && PolyGlueTimestamp.fromDate(new Date(-1)) === -1000n, "a Date conversion differs");
    throws((error) => error instanceof RangeError, () => PolyGlueTimestamp.toDate(-1n), "a Date conversion must not round");
}

// A JavaScript planner uses floor division for negative durations and hands a planner inside a variant back to its caller.
function javaScriptPlanner(api) {
    const { Event, PolyGlueDate } = api;
    return {
        next: (event) => new Event(event.title, PolyGlueDate.fromEpochDays(event.day.epochDays + 1), event.at + 1n, event.length * 2n, grow(api, event.shape), { previous: event.shape }),
        shift: (day, at, length) => at + BigInt(day.epochDays) * 86400000000n + floorDivide(length, 1000n),
        grow: (shape) => grow(api, shape),
        keep: (holder) => holder,
        reverse: (agenda) => new api.Agenda(agenda.days.toReversed(), agenda.starts.toReversed(), agenda.lengths.toReversed(), agenda.ids.toReversed(), agenda.groups.toReversed(), agenda.tables.toReversed()),
    };
}

// C++ calls a JavaScript planner, so the same values cross from JavaScript.
function verifyJavaScriptPlanner(api) {
    check(api.Planner.verify(javaScriptPlanner(api)) === 5, "C++ must accept the JavaScript planner");
}

function sameSet(set, items) {
    return set instanceof Set && set.size === items.length && items.every((item) => set.has(item));
}

function sampleShelf(api) {
    const { Book, Shelf } = api;
    const first = new Book("Dune", new Set(["classic", "sf"]), new Map([["ana", 5], ["bob", 3]]), { note: "worn" });
    const second = new Book("Emma", new Set(), new Map());
    return new Shelf("top", [first, second], [1, null, 3], [[1, 2], [3]]);
}

// JavaScript calls the C++ bookshelf, so lists of records with sets, maps and optional fields, optional and nested elements and renamed overloads cross from C++.
function verifyNativeBookshelf(api, bookshelf) {
    const { Book, Availability, PolyGlueError, PolyGlueStatus } = api;
    const arranged = bookshelf.arrange(sampleShelf(api));
    const [emma, dune] = arranged.books;
    check(arranged.label === "top!" && arranged.books.length === 2 && emma instanceof Book && emma.title === "Emma" && emma.note === null, "a list of records differs");
    check(sameSet(dune.tags, ["classic", "sf"]) && dune.ratings.get("ana") === 5 && dune.ratings.size === 2 && dune.note === "worn", "a set, map or optional field inside a list differs");
    check(sameItems(arranged.slots, [3, null, 1]) && arranged.grid.length === 2 && sameItems(arranged.grid[0], [3]) && sameItems(arranged.grid[1], [2, 1]), "optional or nested elements differ");

    dune.tags.add("changed");
    arranged.books.push(emma);
    check(!dune.tags.has("changed") && arranged.books.length === 2, "a record must hand out copies of its collections");

    const smallest = -(2n ** 63n);
    check(sameSet(bookshelf.merge(new Set([smallest, 1n]), new Set([1n, 2n])), [smallest, 1n, 2n]), "a set of int64 differs");

    const indexed = bookshelf.index([dune, emma]);
    check(indexed instanceof Map && indexed.size === 2 && indexed.get("Dune").ratings.get("bob") === 3 && indexed.get("Emma").tags.size === 0, "a map of records differs");

    const counted = bookshelf.count(new Set([Availability.On, Availability.Auto]));
    check(counted.size === 2 && counted.get(Availability.On) === 1 && counted.get(Availability.Auto) === -7, "a map with enum keys differs");
    check(bookshelf.findByCode(7) === "code-7" && bookshelf.findByTitle("Emma") === 4, "renamed overloads differ");

    const low = "00000000-0000-4000-8000-0000000000ff";
    const high = "ff000000-0000-4000-8000-000000000001";
    check(bookshelf.newest(new Set([low, high]), low) === high, "a uuid must keep its 16 network-order bytes");
    throws((error) => error instanceof TypeError, () => bookshelf.newest(new Set(), "FF000000-0000-4000-8000-000000000001"), "a uuid must be canonical lowercase text");

    throws((error) => error instanceof TypeError, () => bookshelf.merge([1n], new Set()), "an array is not a set");
    throws((error) => error instanceof TypeError, () => bookshelf.merge(new Set([1]), new Set()), "an int64 key must be a bigint");
    throws((error) => error instanceof RangeError, () => bookshelf.count(new Set([5])), "an undeclared enum key must be rejected");
    throws((error) => error instanceof TypeError, () => bookshelf.index([dune, "Emma"]), "every list element must be a record");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => bookshelf.findByTitle("\ud800"), "an unpaired surrogate must be rejected");
}

// A JavaScript bookshelf answers with the same collections, so C++ checks them crossing from JavaScript, and a JavaScript list with a wrong element fails the call.
function javaScriptBookshelf(api) {
    const { Shelf } = api;
    return {
        arrange: (shelf) => new Shelf(`${shelf.label}!`, shelf.books.slice().reverse(), shelf.slots.slice().reverse(), shelf.grid.map((row) => row.slice().reverse()).reverse()),
        merge: (left, right) => new Set([...left, ...right]),
        index: (books) => new Map(books.map((book) => [book.title, book])),
        count: (availabilities) => new Map(Array.from(availabilities, (availability) => [availability, availability])),
        findByCode: (code) => `code-${code}`,
        findByTitle: (title) => title.length,
        newest: (ids, latest) => [...ids, latest].sort().at(-1),
    };
}

function verifyJavaScriptBookshelf(api) {
    const { PolyGlueError } = api;
    const bookshelf = javaScriptBookshelf(api);
    check(api.Bookshelf.verify(bookshelf) === 7, "C++ must accept the JavaScript bookshelf");
    throws((error) => error instanceof PolyGlueError, () => api.Bookshelf.verify({ ...bookshelf, index: () => new Map([["Dune", "not a book"]]) }), "a wrong map value from JavaScript must fail");
    throws((error) => error instanceof PolyGlueError, () => api.Bookshelf.verify({ ...bookshelf, merge: () => [1n] }), "a JavaScript array is not a set result");
}

// JavaScript calls the C++ referee with results inside a record, an optional and a list, and as parameters, and gets frozen results back.
function verifyNativeReferee(api, referee) {
    const { Verdict, Denial, Failure } = api;
    const reviewed = referee.review(new Verdict({ ok: true, value: 41 }, { ok: false, error: new Failure(3, "late") }));
    check(reviewed.points.ok && reviewed.points.value === 42 && !reviewed.note.ok && reviewed.note.error.code === 3 && reviewed.note.error.detail === "late", "the reviewed verdict differs");
    check(Object.isFrozen(reviewed.points) && Object.isFrozen(reviewed.note), "results inside a record must be frozen");
    const noted = referee.review(new Verdict({ ok: false, error: Denial.Locked }, { ok: true, value: "fine" }));
    check(!noted.points.ok && noted.points.error === Denial.Locked && noted.note.ok && noted.note.value === "fine!", "the noted verdict differs");
    const doubled = referee.pick({ ok: true, value: 21 });
    check(doubled.ok && doubled.value === 42 && referee.pick(null) === null && referee.pick({ ok: false, error: Denial.Expired }).error === Denial.Expired, "picked scores differ");
    const tallied = referee.tally([{ ok: true, value: 1 }, { ok: false, error: Denial.Locked }], { ok: true });
    check(tallied.length === 2 && !tallied[0].ok && tallied[0].error === Denial.Locked && tallied[1].value === 1, "tallied scores differ");
    check(referee.tally([{ ok: true, value: 1 }], { ok: false, error: new Failure(9, "stop") }).length === 0, "an unfinished tally must be empty");
    throws((error) => error instanceof TypeError, () => new Verdict({ value: 1 }, { ok: true, value: "x" }), "a result without an ok flag must be rejected");
    throws((error) => error instanceof TypeError || error instanceof RangeError, () => referee.tally([{ ok: true, value: "one" }], { ok: true }), "a result with a wrong value must be rejected");
}

// A JavaScript referee answers like the C++ one, so C++ checks results crossing from JavaScript in every position.
function verifyJavaScriptReferee(api) {
    const { Verdict, PolyGlueError } = api;
    const referee = {
        review: (verdict) => new Verdict(verdict.points.ok ? { ok: true, value: verdict.points.value + 1 } : verdict.points, verdict.note.ok ? { ok: true, value: `${verdict.note.value}!` } : verdict.note),
        pick: (score) => (score === null || !score.ok ? score : { ok: true, value: score.value * 2 }),
        tally: (scores, done) => (done.ok ? scores.slice().reverse() : []),
    };
    check(api.Referee.verify(referee) === 8, "C++ must accept the JavaScript referee");
    throws((error) => error instanceof PolyGlueError, () => api.Referee.verify({ ...referee, pick: () => ({ value: 1 }) }), "a JavaScript result without an ok flag must fail");
}

// Writing to a payload that a variant or a result returned changes only that copy, for a value JavaScript created and for one C++ returned.
function verifyValuesStayUnchanged(api) {
    const { Attachment, Folder, Planner } = api;
    const created = new Folder(Attachment.Photo(new Uint8Array([1, 2])), { ok: true, value: new Uint8Array([3]) });
    const filed = Planner.file(created);

    for (const folder of [created, filed]) {
        const hash = folder.hashCode();
        folder.attachment.value[0] = 9;
        folder.scan.value[0] = 9;
        check(folder.attachment.value[0] === 1 && folder.scan.value[0] === 3 && folder.hashCode() === hash, "writing to a returned payload must not change the folder");
        check(Object.keys(folder.attachment).join(",") === "tag,value" && Object.isFrozen(folder.attachment), "a variant must keep its tag and value");
    }

    check(created.equals(filed), "a folder that crossed C++ must equal the one sent");
    const pages = Attachment.Pages([1, 2]);
    pages.value.length = 0;
    check(pages.value.length === 2 && Attachment.equals(pages, Attachment.Pages([1, 2])), "writing to returned pages must not change the attachment");
    check(Object.is(new api.Failure(-0, "zero").code, 0), "an integer must have no negative zero");
}

export async function verifyInterop(api) {
    verifyConstants(api);
    verifyValuesStayUnchanged(api);

    verifyNativeAccount(api, api.Account.create());
    verifyJavaScriptAccount(api);
    const planner = api.Planner.create();
    verifyNativePlanner(api, planner);
    verifyJavaScriptPlanner(api);
    await verifyCollection(api, planner);
    verifyNativeBookshelf(api, api.Bookshelf.create());
    verifyJavaScriptBookshelf(api);
    verifyNativeReferee(api, api.Referee.create());
    verifyJavaScriptReferee(api);
}

// Hands a JavaScript planner to C++, which returns it inside a variant, and drops the proxy without releasing it.
function dropPlanner(api, planner, collected) {
    const local = javaScriptPlanner(api);
    collected.register(local, "planner");
    const kept = planner.keep(api.Holder.Owner(local));
    check(kept.value.grow(api.Shape.Point()).tag === "Circle", "the returned planner must reach the JavaScript implementation");
}

// The proxy C++ returned holds the last native owner of the JavaScript planner. Nobody releases it, so once the garbage collector collects the proxy, the bridge releases its owner, native code drops the planner and the planner itself becomes collectable.
async function verifyCollection(api, planner) {
    if (typeof globalThis.gc !== "function") {
        throw new Error("Run this check with the garbage collector exposed");
    }

    let collected = false;
    const registry = new FinalizationRegistry(() => {
        collected = true;
    });
    dropPlanner(api, planner, registry);

    for (let attempt = 0; attempt < 200 && !collected; attempt += 1) {
        globalThis.gc();
        await new Promise((resolve) => setTimeout(resolve, 10));
    }

    check(collected, "the garbage collector must release a proxy nobody released");
}
