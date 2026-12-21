import { Animal, Darkroom, Dog, Keeper, PageInt64, PageTag, PolyGlue, PolyGlueData, PolyGlueWeakRef, Proof, Sighting, Tag, TagPage, Timer } from "./bundle/advanced.mjs";
import type { Feed, PolyGlueAsyncCall, Resident } from "./bundle/advanced.mjs";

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
    const alarm: Promise<string> = Timer.alarm("tea", 4);
    const lingering: PolyGlueAsyncCall<number> = Timer.shared().startLinger(1);
    const alarmCall: Promise<string> = Timer.startAlarm("tea", 4).promise;
    const stream: AsyncIterable<bigint> = keeper.count(3n);
    const feed: Feed = { values: async function* () { yield 1n; }, names: async function* () { yield "rex"; }, labels: async function* () { yield new Tag("a", 1); }, pages: async function* () { yield new TagPage([], 0n); }, dogs: async function* () { yield local; }, photos: async function* () { yield PolyGlueData.allocate(1); }, proofs: async function* () { yield new Proof(PolyGlueData.allocate(1), "dawn"); }, aborted: (signal: AbortSignal) => signal.aborted };
    const names: AsyncIterable<string> = keeper.relayNames(feed);
    const photo: PolyGlueData = PolyGlueData.copyOf(new Uint8Array([1, 2]));
    const checksum: number = Darkroom.create().checksum(photo);

    // @ts-expect-error A view parameter takes a PolyGlueData, not a Uint8Array.
    Darkroom.create().checksum(new Uint8Array(1));
    const weak: PolyGlueWeakRef<Darkroom> = Darkroom.weaken(Darkroom.create());
    const locked: Darkroom | null = new Sighting("door", weak).target.lock();

    // @ts-expect-error A WeakRef field takes a PolyGlueWeakRef, not the interface itself.
    new Sighting("door", Darkroom.create());

    // An interface is a class: a reference narrows with instanceof, a JavaScript implementation may extend it, and a class implemented in another language cannot be constructed or extended.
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

    // @ts-expect-error A CancellationToken parameter takes an AbortSignal.
    Timer.shared().probe(1, true);
    // @ts-expect-error A stream carries the declared element type.
    const wrong: AsyncIterable<string> = keeper.count(1n);

    let total = BigInt(checksum + photo.size) + counts.total + same.total + BigInt(probed + described.length + (await alarm).length + (animal?.legs() ?? 0) + (narrowed?.legs() ?? 0) + puppy.legs()) + BigInt(keeper.check(feed)) + BigInt(locked === null ? 0 : 1);

    for await (const value of stream) {
        total += value;
    }

    for await (const name of names) {
        total += BigInt(name.length);
    }

    return total + BigInt(wrong === null ? 0 : 1);
}
