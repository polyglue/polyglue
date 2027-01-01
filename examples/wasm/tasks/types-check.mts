import { PolyGlue, ServiceRegistry } from "./generated/support/wasm/polyglue.mjs";
import { Parcel, PostOffice, Setup, Courier } from "./generated/js/tasks.mjs";
import type { Label, Customer, Progress } from "./generated/js/tasks.mjs";

// An async operation answers with a promise, a callback is a plain function and a JavaScript courier implements its async operations with promises.
export async function check(): Promise<number> {
    await PolyGlue.load();
    const postOffice = PostOffice.shared();
    const doubled: bigint = await postOffice.twice(2n);
    const shared: PostOffice = PostOffice.shared();
    const created: PostOffice = PostOffice.create();
    const opened: number = PostOffice.opened();
    const tripled: Promise<bigint> = shared.twice(3n);
    PolyGlue.release(created);
    const described: Promise<string> = postOffice.describe(new Parcel("a", 1));
    const refused: Promise<void> = postOffice.refuse();
    const progress: Progress = (done, total) => done < total;
    const label: Label = (value) => value.toUpperCase();
    const customer: Customer = { watch: (step) => (step(1, 2) ? 1 : 0), hold: () => undefined };
    ServiceRegistry.set(Courier, { deliver: async (parcel) => parcel.name, check: async () => undefined });

    // @ts-expect-error An async operation does not answer synchronously.
    const immediate: bigint = postOffice.twice(1n);
    // @ts-expect-error A courier implements its async operations with promises.
    ServiceRegistry.set(Courier, { deliver: (parcel: Parcel) => parcel.name, check: async () => undefined });
    // @ts-expect-error A callback has the declared parameter types.
    postOffice.count(1, (done: string) => done.length > 0);

    await refused.catch(() => undefined);
    return Number(doubled) + Number(await tripled) + opened + (await described).length + postOffice.count(2, progress) + (await postOffice.name(label, "a")).length + postOffice.serve(customer) + Number(immediate);
}
