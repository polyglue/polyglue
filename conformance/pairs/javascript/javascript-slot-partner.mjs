import { ServiceRegistry } from "../generated/support/wasm/polyglue.mjs";
import { Clerk } from "../generated/js/pairs.mjs";

import { JavaScriptClerk } from "./javascript-clerk.mjs";

// The partner that JavaScript implements for the service slot of Clerk.
export class JavaScriptSlotPartner {
    setClerk(number) {
        ServiceRegistry.set(Clerk, new JavaScriptClerk(number));
    }

    clearClerk() {
        ServiceRegistry.clear(Clerk);
    }
}
