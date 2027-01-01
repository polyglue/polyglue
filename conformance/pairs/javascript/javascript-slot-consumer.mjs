import { PolyGlueStatus, ServiceRegistry } from "../generated/support/wasm/polyglue.mjs";
import { Clerk } from "../generated/js/pairs.mjs";

import { JavaScriptRecorder } from "./javascript-recorder.mjs";

// Reaches the clerk of a partner through its slot from JavaScript and records each passed case.
export class JavaScriptSlotConsumer {
    constructor(partner, recorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    // Reports whether the slot is empty and a call through the clerk fails because of it.
    static async isEmpty(clerk) {
        return !ServiceRegistry.contains(Clerk) && (await JavaScriptRecorder.failure(() => clerk.name())) === PolyGlueStatus.MissingService;
    }

    async verify() {
        ServiceRegistry.clear(Clerk);
        const clerk = ServiceRegistry.get(Clerk);
        this.require(await JavaScriptSlotConsumer.isEmpty(clerk), "missing-service");
        this.partner.setClerk(31);
        this.require(this.answers(clerk, 31), "set");
        this.partner.setClerk(32);
        this.require(this.answers(clerk, 32), "replace");
        this.partner.clearClerk();
        this.require(await JavaScriptSlotConsumer.isEmpty(clerk), "clear");
    }

    answers(clerk, number) {
        return ServiceRegistry.contains(Clerk) && clerk.name() === [this.recorder.provider, number].join(":");
    }

    require(condition, name) {
        this.recorder.require(condition, "services.slot." + name, "input-output");
    }
}
