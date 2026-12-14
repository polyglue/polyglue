import { Agenda, Sharing, Book, Account, Denial, Event, Failure, Holder, Bookshelf, AVAILABILITIES, Availability, FLOOR, HEADER, NAMES, Planner, PolyGlue, PolyGlueDate, PolyGlueTimestamp, SMALLEST, ServiceRegistry, Shape, Shelf, Verdict } from "./bundle/checks.mjs";

// A result is a discriminated union, so TypeScript reaches the value or the error only after checking ok.
export async function check(): Promise<number> {
    await PolyGlue.load();
    const account: Account = Account.create();
    const availabilities: ReadonlyArray<Availability> = account.availabilities([Availability.On, Availability.Auto]);
    const sharing: ReadonlyArray<Sharing> = account.sharing([Sharing.Read, Sharing.combine(Sharing.Write, Sharing.Remote)]);
    const login = account.login("ana");
    const reset = account.reset("");
    let total = availabilities.length + sharing.length;

    if (login.ok) {
        total += login.value;
    } else {
        const denial: Denial = login.error;
        total += denial;
    }

    if (!reset.ok) {
        const failure: Failure = reset.error;
        total += failure.code;
    }

    const implementation: Account = {
        availabilities: (input) => input,
        sharing: (input) => input,
        login: () => ({ ok: false, error: Denial.Expired }),
        reset: () => ({ ok: true }),
    };
    total += Account.verify(implementation);

    const failed: ReturnType<Account["login"]> = { ok: false, error: Denial.Locked };
    // @ts-expect-error A failure result has no value.
    const missing: number = failed.value;
    // @ts-expect-error A result needs its ok tag.
    const untagged: ReturnType<Account["reset"]> = {};
    // @ts-expect-error A constant list is read-only.
    NAMES.push("c");
    const verdict = new Verdict({ ok: true, value: 1 }, { ok: false, error: new Failure(1, "late") });
    const points: number = verdict.points.ok ? verdict.points.value : 0;
    // @ts-expect-error A result inside a record needs its ok tag.
    new Verdict({ value: 1 }, { ok: true, value: "x" });
    // @ts-expect-error A bytes constant is read-only.
    HEADER?.fill(0);
    const floor: bigint | null = FLOOR;
    // @ts-expect-error A list of enums does not accept a plain number.
    account.availabilities([5]);
    const smallest: bigint = SMALLEST;
    const first: Availability | undefined = AVAILABILITIES[0];
    return total + points + Number(smallest > 0n) + Number(floor ?? 0n) + (first ?? 0) + missing + Number(untagged.ok) + (await planShapes()) + shelve();
}

// A variant is a discriminated union on its tag, a date is a calendar wrapper and a timestamp and a duration are bigint.
async function planShapes(): Promise<number> {
    const planner: Planner = Planner.create();
    const event = new Event("launch", new PolyGlueDate(2000, 2, 29), PolyGlueTimestamp.fromDate(new Date(0)), 5n, Shape.Circle(1.5), { previous: Shape.Point() });
    const next: Event = planner.next(event);
    const shape: Shape = planner.grow(Shape.Badge(new Failure(1, "x")));
    const agenda: Agenda = planner.reverse(new Agenda([next.day], [next.at], [next.length], ["00000000-0000-4000-8000-0000000000ff"], [new Set(["oak"])], [new Map([["oak", 2]])]));
    let total = next.day.year + Number(planner.shift(next.day, next.at, next.length) > 0n) + agenda.days.length + (agenda.tables[0]?.get("oak") ?? 0);

    switch (shape.tag) {
        case "Circle":
            total += shape.value;
            break;
        case "Label":
            total += shape.value.length;
            break;
        case "Badge":
            total += shape.value.code;
            break;
        case "Point":
            break;
    }

    const circle: Extract<Shape, { readonly tag: "Circle" }> = Shape.Circle(2);
    // @ts-expect-error An empty case has no value.
    const empty: number = Shape.Point().value;
    // @ts-expect-error A case payload keeps its type.
    Shape.Label(3);
    // @ts-expect-error A JavaScript Date is not a calendar date.
    planner.shift(new Date(0), 0n, 0n);
    // @ts-expect-error A timestamp is a bigint, not a number.
    planner.shift(next.day, 0, 0n);
    const holder: Holder = planner.keep(Holder.Empty());
    total += holder.tag === "Empty" ? 1 : 0;
    const moment: Date = PolyGlueTimestamp.toDate(next.at);
    return total + circle.value + empty + moment.getTime();
}

// A list of records is a read-only array, a set and a map are read-only collections, and overloads keep their JavaScript names.
function shelve(): number {
    const bookshelf: Bookshelf = Bookshelf.create();
    const book = new Book("Dune", new Set(["sf"]), new Map([["ana", 5]]), { note: null });
    const shelf: Shelf = bookshelf.arrange(new Shelf("top", [book], [1, null], [[1]]));
    const books: ReadonlyArray<Book> = shelf.books;
    const tags: ReadonlySet<string> = books[0]?.tags ?? new Set();
    const ratings: ReadonlyMap<string, number> = books[0]?.ratings ?? new Map();
    const merged: ReadonlySet<bigint> = bookshelf.merge(new Set([1n]), new Set([2n]));
    const counted: ReadonlyMap<Availability, number> = bookshelf.count(new Set([Availability.On]));
    const indexed: ReadonlyMap<string, Book> = bookshelf.index(books);
    const newest: string = bookshelf.newest(new Set(["00000000-0000-4000-8000-0000000000ff"]), "ff000000-0000-4000-8000-000000000001");
    // @ts-expect-error A set of int64 holds bigint keys.
    bookshelf.merge(new Set([1]), new Set());
    // @ts-expect-error A set is not an array.
    bookshelf.merge([1n], new Set());
    // @ts-expect-error A read-only list cannot grow.
    shelf.books.push(book);
    // @ts-expect-error Overloads keep their JavaScript names, not the IDL name.
    bookshelf.find(1);
    const total = tags.size + ratings.size + merged.size + counted.size + indexed.size + bookshelf.findByCode(1).length + bookshelf.findByTitle("x") + (shelf.slots[1] ?? 0) + (shelf.grid[0]?.[0] ?? 0) + newest.length;
    return total;
}
