import { PolyGlue, PolyGlueData, PolyGlueWeakRef } from "./generated/support/wasm/polyglue.mjs";
import { Animal, Darkroom, Dog, Keeper, PageInt64, Proof, Sighting, Tag, TagPage, Timer } from "./generated/js/advanced.mjs";
import type { Feed, Resident } from "./generated/js/advanced.mjs";

// Inheritance, generic records and AsyncIterable streams keep their TypeScript types.
export async function check(): Promise<bigint> {
    await PolyGlue.load();
    const keeper: Keeper = Keeper.create();
    const resident: Resident = keeper.adopt();
    const animal: Animal | null = resident instanceof Animal ? resident : null;
    const local: Dog = { name: () => "Bo", legs: () => 3, bark: (times: number) => "yip".repeat(times) };
    const described: string = keeper.describe(local);
    const page: TagPage = new TagPage([new Tag("a", 1)], 1n);
    const counts: PageInt64 = keeper.counts(1);
    const alarm: Promise<string> = Timer.alarm("tea", 4);
    const signal: AbortSignal = new AbortController().signal;
    const lingering: Promise<number> = Timer.shared().linger(1, { signal });
    const alarmCall: Promise<string> = Timer.alarm("tea", 4, { signal: null });

    // @ts-expect-error Only an AbortSignal cancels a call.
    void Timer.alarm("tea", 4, { signal: "stop" });
    const stream: AsyncIterable<bigint> = keeper.count(3n);
    const feed: Feed = { values: async function* () { yield 1n; }, names: async function* () { yield "rex"; }, labels: async function* () { yield new Tag("a", 1); }, pages: async function* () { yield new TagPage([], 0n); }, dogs: async function* () { yield local; }, photos: async function* () { yield PolyGlueData.allocate(1); }, proofs: async function* () { yield new Proof(PolyGlueData.allocate(1), "dawn"); } };
    const names: AsyncIterable<string> = keeper.relayNames(feed);
    const photo: PolyGlueData = PolyGlueData.copyOf(new Uint8Array([1, 2]));
    const checksum: number = Darkroom.create().checksum(photo);

    // @ts-expect-error A view parameter takes a PolyGlueData, not a Uint8Array.
    Darkroom.create().checksum(new Uint8Array(1));
    const weak: PolyGlueWeakRef<Darkroom> = new PolyGlueWeakRef(Darkroom.create());
    const locked: Darkroom | null = new Sighting("door", weak).target.lock();

    // @ts-expect-error A WeakRef field takes a PolyGlueWeakRef, not the interface itself.
    new Sighting("door", Darkroom.create());

    // A reference narrows with instanceof, a JavaScript implementation may extend the class of its interface, and no interface can be constructed.
    const narrowed: Dog | null = resident instanceof Dog ? resident : null;

    class Puppy extends Dog {
        name(): string {
            return "Pip";
        }

        legs(): number {
            return 4;
        }

        bark(times: number): string {
            return "arf".repeat(times);
        }
    }

    const puppy: Animal = new Puppy();

    // @ts-expect-error An interface class is abstract.
    new Dog();
    // @ts-expect-error A class implemented in another language has no public constructor.
    new Keeper();

    // @ts-expect-error A stream carries the declared element type.
    const wrong: AsyncIterable<string> = keeper.count(1n);

    let total = BigInt(checksum + photo.size) + counts.total + page.total + BigInt(described.length + (await alarm).length + (animal?.legs() ?? 0) + (narrowed?.legs() ?? 0) + puppy.legs()) + BigInt(locked === null ? 0 : 1);

    for await (const value of stream) {
        total += value;
    }

    for await (const name of names) {
        total += BigInt(name.length);
    }

    return total + BigInt(wrong === null ? 0 : 1);
}
