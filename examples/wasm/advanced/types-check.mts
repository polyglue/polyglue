import { Animal, Dog, Keeper, PageInt64, PageTag, PolyGlue, Tag, TagPage, Timer } from "./bundle/advanced.mjs";
import type { Feed, Resident } from "./bundle/advanced.mjs";

// Inheritance, generic records, AbortSignal parameters and AsyncIterable streams keep their TypeScript types.
export async function check(): Promise<bigint> {
    await PolyGlue.load();
    const keeper: Keeper = Keeper.create();
    const resident: Resident = keeper.adopt();
    const dog: Dog | null = Dog.cast(resident);
    const animal: Animal | null = Animal.cast(dog);
    const local: Dog = { name: () => "Bo", legs: () => 3, bark: (times: number) => "yip".repeat(times) };
    const described: string = keeper.describe(local);
    const page: TagPage = new PageTag([new Tag("a", 1)], 1n);
    const same: PageTag = page;
    const counts: PageInt64 = keeper.counts(1);
    const probed: number = Timer.shared().probe(1, new AbortController().signal);
    const stream: AsyncIterable<bigint> = keeper.count(3n);
    const feed: Feed = { values: async function* () { yield 1n; }, names: async function* () { yield "rex"; }, labels: async function* () { yield new Tag("a", 1); }, pages: async function* () { yield new TagPage([], 0n); }, dogs: async function* () { yield local; }, aborted: (signal: AbortSignal) => signal.aborted };
    const names: AsyncIterable<string> = keeper.relayNames(feed);

    // @ts-expect-error A CancellationToken parameter takes an AbortSignal.
    Timer.shared().probe(1, true);
    // @ts-expect-error A stream carries the declared element type.
    const wrong: AsyncIterable<string> = keeper.count(1n);

    let total = counts.total + same.total + BigInt(probed + described.length + (animal?.legs() ?? 0)) + BigInt(keeper.check(feed));

    for await (const value of stream) {
        total += value;
    }

    for await (const name of names) {
        total += BigInt(name.length);
    }

    return total + BigInt(wrong === null ? 0 : 1);
}
