import { PolyGlue } from "../../generated/support/wasm/polyglue.mjs";
import { BatteryMonitor, BatterySubscription, LevelFeed, LevelMark, LevelMeter, LevelRule, LevelSubscription, LevelUnit } from "../../subscriptions/generated/js/subscriptions.mjs";
import type { BatteryListener, LevelAuditor, LevelCheck, LevelListener } from "../../subscriptions/generated/js/subscriptions.mjs";

export async function listen(): Promise<number> {
    await PolyGlue.load();
    const monitor: BatteryMonitor = BatteryMonitor.create();
    const levels: number[] = [];
    const listener: BatteryListener = (level: number): void => {
        levels.push(level);
    };
    monitor.setListener(listener);
    monitor.setListener(null);
    const subscription: BatterySubscription = monitor.subscribe(listener);
    const delivered: number = monitor.report(10);
    subscription.cancel();
    const active: boolean = subscription.active();
    monitor.close();
    return active ? -1 : delivered + levels.length;
}

export async function deliver(): Promise<number> {
    const levels: number[] = [];
    const listener: LevelListener = {
        async receive(level: number): Promise<void> {
            levels.push(level);
        },
    };
    const feed: LevelFeed = LevelFeed.create(8);
    await feed.setListener(listener);
    await feed.setListener(null);
    const subscription: LevelSubscription = await feed.subscribe(listener);
    const delivered: number = await feed.publish(1);
    await subscription.cancel();
    await feed.close();
    return delivered + levels.length;
}

export async function measure(): Promise<number> {
    const check: LevelCheck = async (level: number): Promise<boolean> => level <= 3;
    const auditor: LevelAuditor = {
        async audit(ask: LevelCheck): Promise<boolean> {
            return ask(1);
        },
    };
    const meter: LevelMeter = LevelMeter.create();
    const limit: LevelCheck = meter.limit(2);
    const within: boolean = await limit(2);
    const note: string = await meter.annotate(7, async (level: number, unit: string): Promise<string> => `${level}${unit}`);
    const applied: boolean = await meter.apply(new LevelRule("rule", check, { backup: null }));
    const inspected: boolean = await meter.inspect(auditor, 1);
    const safe: number = await meter.measure(5, check);
    const unit: string = LevelUnit.PERCENT;
    const lowest: bigint = LevelMark.LOWEST;
    return unit !== "" && lowest < 0n && within && applied && inspected ? safe + note.length : -1;
}
