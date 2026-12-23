import { Clerk, ServiceRegistry, SlotPartner } from "pairs";

import { TypeScriptClerk } from "./typescript-clerk.mjs";

// The partner that TypeScript implements for the service slot of Clerk.
export class TypeScriptSlotPartner extends SlotPartner {
  setClerk(number: number): void {
    ServiceRegistry.set(Clerk, new TypeScriptClerk(number));
  }

  clearClerk(): void {
    ServiceRegistry.clear(Clerk);
  }

  notifyClerk(): void {
    ServiceRegistry.notify(Clerk);
  }
}
