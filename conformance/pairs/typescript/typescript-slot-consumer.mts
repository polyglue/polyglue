import { Clerk, PolyGlueStatus, ServiceRegistry } from "pairs";
import type { SlotPartner } from "pairs";

import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// Reaches the clerk of a partner through its slot from TypeScript and records each passed case.
export class TypeScriptSlotConsumer {
  readonly partner: SlotPartner;
  readonly recorder: TypeScriptRecorder;

  constructor(partner: SlotPartner, recorder: TypeScriptRecorder) {
    this.partner = partner;
    this.recorder = recorder;
  }

  // Reports whether the slot is empty and a call through the clerk fails because of it.
  static isEmpty(clerk: Clerk): boolean {
    return !ServiceRegistry.contains(Clerk) && TypeScriptRecorder.failure(() => clerk.name()) === PolyGlueStatus.MissingService;
  }

  async verify(): Promise<void> {
    ServiceRegistry.clear(Clerk);
    const clerk = ServiceRegistry.get(Clerk);
    this.require(TypeScriptSlotConsumer.isEmpty(clerk), "missing-service");
    let signals = 0;
    const observation = ServiceRegistry.observe(Clerk, () => {
      signals += 1;
    });
    this.partner.setClerk(1);
    const set = await TypeScriptRecorder.becomes(() => signals > 0);
    this.require(this.holds(clerk, 1), "set");
    const before = signals;
    this.partner.notifyClerk();
    const notified = await TypeScriptRecorder.becomes(() => signals > before);
    this.partner.setClerk(2);
    this.require(this.holds(clerk, 2), "replace");
    observation.close();
    const count = signals;
    this.partner.clearClerk();
    await TypeScriptRecorder.pause(1);
    this.require(set && notified && signals === count, "observe");
    this.require(TypeScriptSlotConsumer.isEmpty(clerk), "clear");
    clerk.release();
  }

  holds(clerk: Clerk, number: number): boolean {
    return ServiceRegistry.contains(Clerk) && clerk.name() === `${this.recorder.provider}:${number}`;
  }

  require(condition: boolean, name: string): void {
    this.recorder.require(condition, `services.slot.${name}`, "input-output");
  }
}
