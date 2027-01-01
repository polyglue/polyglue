import { PolyGlue, PolyGlueStatus, ServiceRegistry } from "../generated/support/wasm/polyglue.mjs";
import { Clerk } from "../generated/js/pairs.mjs";
import type { SlotPartner } from "../generated/js/pairs.mjs";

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

    verify(): void {
        ServiceRegistry.clear(Clerk);
        const clerk = ServiceRegistry.get(Clerk);
        this.require(TypeScriptSlotConsumer.isEmpty(clerk), "missing-service");
        this.partner.setClerk(1);
        this.require(this.holds(clerk, 1), "set");
        this.partner.setClerk(2);
        this.require(this.holds(clerk, 2), "replace");
        this.partner.clearClerk();
        this.require(TypeScriptSlotConsumer.isEmpty(clerk), "clear");
        PolyGlue.release(clerk);
    }

    holds(clerk: Clerk, number: number): boolean {
        return ServiceRegistry.contains(Clerk) && clerk.name() === `${this.recorder.provider}:${number}`;
    }

    require(condition: boolean, name: string): void {
        this.recorder.require(condition, `services.slot.${name}`, "input-output");
    }
}
