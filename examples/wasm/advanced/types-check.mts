import { Animal, Dog, PageInt64, PageTag, Tag, TagPage, Timer, loadBindings } from "./bundle/polyglue-wasm.mjs";
import type { Bindings, Feed, Keeper, Named } from "./bundle/polyglue-wasm.mjs";

// Inheritance, generic records, AbortSignal parameters and AsyncIterable streams keep their TypeScript types.
export async function check(createModule: (options: Record<string, unknown>) => Promise<object>): Promise<bigint> {
    const bindings: Bindings = await loadBindings(createModule);
    const keeper: Keeper = bindings.Keeper.create();
    const named: Named = keeper.adopt();
    const dog: Dog | null = Dog.cast(named);
    const animal: Animal | null = Animal.cast(dog);
    const local: Dog = { name: () => "Bo", legs: () => 3, bark: (times: number) => "yip".repeat(times) };
    const described: string = keeper.describe(local);
    const page: TagPage = new PageTag([new Tag("a", 1)], 1n);
    const same: PageTag = page;
    const counts: PageInt64 = keeper.counts(1);
    const probed: number = bindings.services.get(Timer).probe(1, new AbortController().signal);
    const stream: AsyncIterable<bigint> = keeper.count(3n);
    const feed: Feed = { values: async function* () { yield 1n; }, aborted: (signal: AbortSignal) => signal.aborted };

    // @ts-expect-error A CancellationToken parameter takes an AbortSignal.
    bindings.services.get(Timer).probe(1, true);
    // @ts-expect-error A stream carries the declared element type.
    const wrong: AsyncIterable<string> = keeper.count(1n);

    let total = counts.total + same.total + BigInt(probed + described.length + (animal?.legs() ?? 0)) + BigInt(keeper.check(feed));

    for await (const value of stream) {
        total += value;
    }

    return total + BigInt(wrong === null ? 0 : 1);
}
