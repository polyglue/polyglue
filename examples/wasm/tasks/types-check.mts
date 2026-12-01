import { Job, Scheduler, Worker, loadBindings } from "./bundle/polyglue-wasm.mjs";
import type { Bindings, Label, Listener, Progress } from "./bundle/polyglue-wasm.mjs";

// An async operation answers with a promise, a callback is a plain function and a JavaScript worker implements its async operations with promises.
export async function check(createModule: (options: Record<string, unknown>) => Promise<object>): Promise<number> {
    const bindings: Bindings = await loadBindings(createModule);
    bindings.Setup.install();
    const scheduler = bindings.services.get(Scheduler);
    const doubled: bigint = await scheduler.twice(2n);
    const described: Promise<string> = scheduler.describe(new Job("a", 1));
    const refused: Promise<void> = scheduler.refuse();
    const progress: Progress = (done, total) => done < total;
    const label: Label = (value) => value.toUpperCase();
    const listener: Listener = { watch: (step) => (step(1, 2) ? 1 : 0), hold: () => undefined };
    bindings.services.set(Worker, { run: async (job) => job.name, check: async () => undefined });

    // @ts-expect-error An async operation does not answer synchronously.
    const immediate: bigint = scheduler.twice(1n);
    // @ts-expect-error A worker implements its async operations with promises.
    bindings.services.set(Worker, { run: (job: Job) => job.name, check: async () => undefined });
    // @ts-expect-error A callback has the declared parameter types.
    scheduler.count(1, (done: string) => done.length > 0);

    await refused.catch(() => undefined);
    return Number(doubled) + (await described).length + scheduler.count(2, progress) + scheduler.once(label, "a").length + scheduler.drive(listener) + Number(immediate);
}
