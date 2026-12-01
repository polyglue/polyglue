import { Access, Book, Denial, Event, Failure, Holder, MODES, Mode, NAMES, PolyGlueDate, PolyGlueTimestamp, SMALLEST, Shape, Shelf, loadBindings } from "./bundle/polyglue-wasm.mjs";
import type { Bindings, Checker, Library, Planner } from "./bundle/polyglue-wasm.mjs";

// A result is a discriminated union, so TypeScript reaches the value or the error only after checking ok.
export async function check(createModule: (options: Record<string, unknown>) => Promise<object>): Promise<number> {
    const bindings: Bindings = await loadBindings(createModule);
    const checker: Checker & { close(): void } = bindings.Checker.create();
    const modes: ReadonlyArray<Mode> = checker.modes([Mode.On, Mode.Auto]);
    const access: ReadonlyArray<Access> = checker.access([Access.Read, Access.combine(Access.Write, Access.Remote)]);
    const login = checker.login("ana");
    const reset = checker.reset("");
    let total = modes.length + access.length;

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

    const implementation: Checker = {
        modes: (input) => input,
        access: (input) => input,
        login: () => ({ ok: false, error: Denial.Expired }),
        reset: () => ({ ok: true }),
    };
    total += bindings.Checker.verify(implementation);

    const failed: ReturnType<Checker["login"]> = { ok: false, error: Denial.Locked };
    // @ts-expect-error A failure result has no value.
    const missing: number = failed.value;
    // @ts-expect-error A result needs its ok tag.
    const untagged: ReturnType<Checker["reset"]> = {};
    // @ts-expect-error A constant list is read-only.
    NAMES.push("c");
    // @ts-expect-error A list of enums does not accept a plain number.
    checker.modes([5]);
    const smallest: bigint = SMALLEST;
    const first: Mode | undefined = MODES[0];
    checker.close();
    return total + Number(smallest > 0n) + (first ?? 0) + missing + Number(untagged.ok) + (await planShapes(bindings)) + shelve(bindings);
}

// A variant is a discriminated union on its tag, a date is a calendar wrapper and a timestamp and a duration are bigint.
async function planShapes(bindings: Bindings): Promise<number> {
    const planner: Planner & { close(): void } = bindings.Planner.create();
    const event = new Event("launch", new PolyGlueDate(2000, 2, 29), PolyGlueTimestamp.fromDate(new Date(0)), 5n, Shape.Circle(1.5), { previous: Shape.Point() });
    const next: Event = planner.next(event);
    const shape: Shape = planner.grow(Shape.Badge(new Failure(1, "x")));
    let total = next.day.year + Number(planner.shift(next.day, next.at, next.length) > 0n);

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
    planner.close();
    return total + circle.value + empty + moment.getTime();
}

// A list of records is a read-only array, a set and a map are read-only collections, and overloads keep their JavaScript names.
function shelve(bindings: Bindings): number {
    const library: Library & { close(): void } = bindings.Library.create();
    const book = new Book("Dune", new Set(["sf"]), new Map([["ana", 5]]), { note: null });
    const shelf: Shelf = library.arrange(new Shelf("top", [book], [1, null], [[1]]));
    const books: ReadonlyArray<Book> = shelf.books;
    const tags: ReadonlySet<string> = books[0]?.tags ?? new Set();
    const ratings: ReadonlyMap<string, number> = books[0]?.ratings ?? new Map();
    const merged: ReadonlySet<bigint> = library.merge(new Set([1n]), new Set([2n]));
    const counted: ReadonlyMap<Mode, number> = library.count(new Set([Mode.On]));
    const indexed: ReadonlyMap<string, Book> = library.index(books);
    const newest: string = library.newest(new Set(["00000000-0000-4000-8000-0000000000ff"]), "ff000000-0000-4000-8000-000000000001");
    // @ts-expect-error A set of int64 holds bigint keys.
    library.merge(new Set([1]), new Set());
    // @ts-expect-error A set is not an array.
    library.merge([1n], new Set());
    // @ts-expect-error A read-only list cannot grow.
    shelf.books.push(book);
    // @ts-expect-error Overloads keep their JavaScript names, not the IDL name.
    library.find(1);
    const total = tags.size + ratings.size + merged.size + counted.size + indexed.size + library.findByCode(1).length + library.findByTitle("x") + (shelf.slots[1] ?? 0) + (shelf.grid[0]?.[0] ?? 0) + newest.length;
    library.close();
    return total;
}
