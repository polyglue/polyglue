import { ServiceRegistry } from "../generated/support/wasm/polyglue.mjs";
import { Clerk, SlotPartner } from "../generated/js/pairs.mjs";

import { TypeScriptClerk } from "./typescript-clerk.mjs";

// The partner that TypeScript implements for the service slot of Clerk.
export class TypeScriptSlotPartner extends SlotPartner {
    setClerk(number: number): void {
        ServiceRegistry.set(Clerk, new TypeScriptClerk(number));
    }

    clearClerk(): void {
        ServiceRegistry.clear(Clerk);
    }
}
