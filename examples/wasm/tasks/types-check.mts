import { Job, PolyGlue, Scheduler, ServiceRegistry, Setup, Worker } from "./bundle/tasks.mjs";
import type { Label, Listener, Progress } from "./bundle/tasks.mjs";

// An async operation answers with a promise, a callback is a plain function and a JavaScript worker implements its async operations with promises.
export async function check(): Promise<number> {
    await PolyGlue.load();
    Setup.install();
    const scheduler = ServiceRegistry.get(Scheduler);
    const doubled: bigint = await scheduler.twice(2n);
    const shared: Scheduler = Scheduler.shared();
    const created: Scheduler & { release(): void } = Scheduler.create();
    const opened: number = Scheduler.opened();
    const tripled: Promise<bigint> = shared.twice(3n);
    created.release();
    const described: Promise<string> = scheduler.describe(new Job("a", 1));
    const refused: Promise<void> = scheduler.refuse();
    const progress: Progress = (done, total) => done < total;
    const label: Label = (value) => value.toUpperCase();
    const listener: Listener = { watch: (step) => (step(1, 2) ? 1 : 0), hold: () => undefined };
    ServiceRegistry.set(Worker, { run: async (job) => job.name, check: async () => undefined });

    // @ts-expect-error An async operation does not answer synchronously.
    const immediate: bigint = scheduler.twice(1n);
    // @ts-expect-error A worker implements its async operations with promises.
    ServiceRegistry.set(Worker, { run: (job: Job) => job.name, check: async () => undefined });
    // @ts-expect-error A callback has the declared parameter types.
    scheduler.count(1, (done: string) => done.length > 0);

    await refused.catch(() => undefined);
    return Number(doubled) + Number(await tripled) + opened + (await described).length + scheduler.count(2, progress) + scheduler.once(label, "a").length + scheduler.drive(listener) + Number(immediate);
}
