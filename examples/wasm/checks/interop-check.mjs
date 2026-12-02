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
    check(api.DEFAULT_MODE === api.Mode.Auto && api.WRITE_ACCESS === api.Access.Write, "enum and flags constants differ");
    check(sameItems(api.NAMES, ["a", "b"]) && sameItems(api.SAMPLES, [1, -2, 3]) && sameItems(api.MODES, [api.Mode.On, api.Mode.Off]), "collection constants differ");
    check([api.NAMES, api.SAMPLES, api.MODES].every(Object.isFrozen), "collection constants must be frozen");
    throws((error) => error instanceof TypeError, () => api.NAMES.push("c"), "a constant list must not change");
}

// JavaScript calls the C++ checker, so enum and flags lists and business results cross from C++.
function verifyNativeChecker(api, checker) {
    const { Access, Denial, Failure, Mode, PolyGlueError, PolyGlueStatus } = api;
    check(sameItems(checker.modes([Mode.On, Mode.Auto]), [Mode.Auto, Mode.On]), "enum list differs");
    check(sameItems(checker.access([Access.Read, Access.Remote]), [Access.Read, Access.Remote]), "flags list differs");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => checker.modes([Mode.On, 5]), "an undeclared enum element must be rejected");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => checker.access([4]), "an undeclared flags bit must be rejected");

    const accepted = checker.login("ana");
    const denied = checker.login("bob");
    check(accepted.ok === true && accepted.value === 42 && Object.isFrozen(accepted), "a success result differs");
    check(denied.ok === false && denied.error === Denial.Locked, "a business error must arrive as a failure result, not an exception");

    const empty = checker.reset("");
    const reset = checker.reset("ana");
    check(empty.ok === false && empty.error instanceof Failure && empty.error.code === 7 && empty.error.detail === "empty user", "a record error differs");
    check(reset.ok === true && !("value" in reset), "a void success differs");
}

// C++ calls a JavaScript checker, so the same values cross from JavaScript, and a malformed result is a runtime error, never a business error.
function verifyJavaScriptChecker(api, bindings) {
    const { Denial, Failure, PolyGlueError, PolyGlueStatus } = api;
    const { Checker } = bindings;
    const checker = {
        modes: (input) => input.slice().reverse(),
        access: (input) => input,
        login: (user) => (user === "ana" ? { ok: true, value: 42 } : { ok: false, error: Denial.Expired }),
        reset: (user) => (user === "" ? { ok: false, error: new Failure(9, "no user") } : { ok: true }),
    };
    check(Checker.verify(checker) === 6, "C++ must accept the JavaScript checker");

    const malformed = { ...checker, login: () => ({ ok: "yes" }) };
    throws((error) => error instanceof PolyGlueError && error.status !== PolyGlueStatus.Ok, () => Checker.verify(malformed), "a malformed result must fail as a runtime error");

    const unknown = { ...checker, modes: () => [5] };
    throws((error) => error instanceof PolyGlueError, () => Checker.verify(unknown), "an undeclared enum element from JavaScript must fail");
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
    };
}

// C++ calls a JavaScript planner, so the same values cross from JavaScript.
function verifyJavaScriptPlanner(api, bindings) {
    check(bindings.Planner.verify(javaScriptPlanner(api)) === 5, "C++ must accept the JavaScript planner");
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

// JavaScript calls the C++ library, so lists of records with sets, maps and optional fields, optional and nested elements and renamed overloads cross from C++.
function verifyNativeLibrary(api, library) {
    const { Book, Mode, PolyGlueError, PolyGlueStatus } = api;
    const arranged = library.arrange(sampleShelf(api));
    const [emma, dune] = arranged.books;
    check(arranged.label === "top!" && arranged.books.length === 2 && emma instanceof Book && emma.title === "Emma" && emma.note === null, "a list of records differs");
    check(sameSet(dune.tags, ["classic", "sf"]) && dune.ratings.get("ana") === 5 && dune.ratings.size === 2 && dune.note === "worn", "a set, map or optional field inside a list differs");
    check(sameItems(arranged.slots, [3, null, 1]) && arranged.grid.length === 2 && sameItems(arranged.grid[0], [3]) && sameItems(arranged.grid[1], [2, 1]), "optional or nested elements differ");

    dune.tags.add("changed");
    arranged.books.push(emma);
    check(!dune.tags.has("changed") && arranged.books.length === 2, "a record must hand out copies of its collections");

    const smallest = -(2n ** 63n);
    check(sameSet(library.merge(new Set([smallest, 1n]), new Set([1n, 2n])), [smallest, 1n, 2n]), "a set of int64 differs");

    const indexed = library.index([dune, emma]);
    check(indexed instanceof Map && indexed.size === 2 && indexed.get("Dune").ratings.get("bob") === 3 && indexed.get("Emma").tags.size === 0, "a map of records differs");

    const counted = library.count(new Set([Mode.On, Mode.Auto]));
    check(counted.size === 2 && counted.get(Mode.On) === 1 && counted.get(Mode.Auto) === -7, "a map with enum keys differs");
    check(library.findByCode(7) === "code-7" && library.findByTitle("Emma") === 4, "renamed overloads differ");

    const low = "00000000-0000-4000-8000-0000000000ff";
    const high = "ff000000-0000-4000-8000-000000000001";
    check(library.newest(new Set([low, high]), low) === high, "a uuid must keep its 16 network-order bytes");
    throws((error) => error instanceof TypeError, () => library.newest(new Set(), "FF000000-0000-4000-8000-000000000001"), "a uuid must be canonical lowercase text");

    throws((error) => error instanceof TypeError, () => library.merge([1n], new Set()), "an array is not a set");
    throws((error) => error instanceof TypeError, () => library.merge(new Set([1]), new Set()), "an int64 key must be a bigint");
    throws((error) => error instanceof RangeError, () => library.count(new Set([5])), "an undeclared enum key must be rejected");
    throws((error) => error instanceof TypeError, () => library.index([dune, "Emma"]), "every list element must be a record");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => library.findByTitle("\ud800"), "an unpaired surrogate must be rejected");
}

// A JavaScript library answers with the same collections, so C++ checks them crossing from JavaScript, and a JavaScript list with a wrong element fails the call.
function javaScriptLibrary(api) {
    const { Shelf } = api;
    return {
        arrange: (shelf) => new Shelf(`${shelf.label}!`, shelf.books.slice().reverse(), shelf.slots.slice().reverse(), shelf.grid.map((row) => row.slice().reverse()).reverse()),
        merge: (left, right) => new Set([...left, ...right]),
        index: (books) => new Map(books.map((book) => [book.title, book])),
        count: (modes) => new Map(Array.from(modes, (mode) => [mode, mode])),
        findByCode: (code) => `code-${code}`,
        findByTitle: (title) => title.length,
        newest: (ids, latest) => [...ids, latest].sort().at(-1),
    };
}

function verifyJavaScriptLibrary(api, bindings) {
    const { PolyGlueError } = api;
    const library = javaScriptLibrary(api);
    check(bindings.Library.verify(library) === 7, "C++ must accept the JavaScript library");
    throws((error) => error instanceof PolyGlueError, () => bindings.Library.verify({ ...library, index: () => new Map([["Dune", "not a book"]]) }), "a wrong map value from JavaScript must fail");
    throws((error) => error instanceof PolyGlueError, () => bindings.Library.verify({ ...library, merge: () => [1n] }), "a JavaScript array is not a set result");
}

export async function verifyInterop(createModule, api) {
    verifyConstants(api);

    const bindings = await api.loadBindings(createModule);
    verifyNativeChecker(api, bindings.Checker.create());
    verifyJavaScriptChecker(api, bindings);
    const planner = bindings.Planner.create();
    verifyNativePlanner(api, planner);
    verifyJavaScriptPlanner(api, bindings);
    await verifyCollection(api, planner);
    verifyNativeLibrary(api, bindings.Library.create());
    verifyJavaScriptLibrary(api, bindings);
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
