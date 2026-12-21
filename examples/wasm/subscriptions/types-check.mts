import { BatteryMonitor, BatterySubscription, PolyGlue } from "./bundle/subscriptions.mjs";
import type { BatteryListener } from "./bundle/subscriptions.mjs";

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
