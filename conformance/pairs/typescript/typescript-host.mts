import { Clerk, Roster, ServiceRegistry } from "pairs";

import { TypeScriptBufferConsumer } from "./typescript-buffer-consumer.mjs";
import { TypeScriptBufferPartner } from "./typescript-buffer-partner.mjs";
import { TypeScriptConsumer } from "./typescript-consumer.mjs";
import { TypeScriptFlowConsumer } from "./typescript-flow-consumer.mjs";
import { TypeScriptFlowPartner } from "./typescript-flow-partner.mjs";
import { TypeScriptModelConsumer } from "./typescript-model-consumer.mjs";
import { TypeScriptModelPartner } from "./typescript-model-partner.mjs";
import { TypeScriptObjectConsumer } from "./typescript-object-consumer.mjs";
import { TypeScriptObjectPartner } from "./typescript-object-partner.mjs";
import { TypeScriptPartner } from "./typescript-partner.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";
import { TypeScriptSlotConsumer } from "./typescript-slot-consumer.mjs";
import { TypeScriptSlotPartner } from "./typescript-slot-partner.mjs";
import { TypeScriptStampConsumer } from "./typescript-stamp-consumer.mjs";
import { TypeScriptStampPartner } from "./typescript-stamp-partner.mjs";
import { TypeScriptTravelConsumer } from "./typescript-travel-consumer.mjs";
import { TypeScriptTravelPartner } from "./typescript-travel-partner.mjs";

// TypeScript as one host of the page or process, whose runner calls each action with the name of a host.
export class TypeScriptHost {
  static join(host: string): void {
    Roster.join(host, new TypeScriptPartner());
    Roster.joinStamps(host, new TypeScriptStampPartner());
    Roster.joinModels(host, new TypeScriptModelPartner());
    Roster.joinObjects(host, new TypeScriptObjectPartner());
    Roster.joinFlows(host, new TypeScriptFlowPartner());
    Roster.joinBuffers(host, new TypeScriptBufferPartner());
    Roster.joinSlots(host, new TypeScriptSlotPartner());
    Roster.joinTravels(host, new TypeScriptTravelPartner());
  }

  static async verify(provider: string): Promise<void> {
    const recorder = new TypeScriptRecorder(provider);
    TypeScriptConsumer.verify(Roster.find(provider), recorder);
    TypeScriptStampConsumer.verify(Roster.findStamps(provider), recorder);
    new TypeScriptModelConsumer(Roster.findModels(provider), recorder).verify();
    new TypeScriptObjectConsumer(Roster.findObjects(provider), recorder).verify();
    await new TypeScriptFlowConsumer(Roster.findFlows(provider), recorder).verify();
    await new TypeScriptBufferConsumer(Roster.findBuffers(provider), recorder).verify();
    await new TypeScriptSlotConsumer(Roster.findSlots(provider), recorder).verify();
    await new TypeScriptTravelConsumer(Roster.findTravels(provider), recorder).verify();
  }

  // Calls the clerk of a host before it detaches, and returns the check that finds the slot empty after that.
  static meet(provider: string): () => void {
    const recorder = new TypeScriptRecorder(provider);
    const clerk = ServiceRegistry.get(Clerk);

    if (clerk.name() !== `${provider}:9`) {
      throw new Error(`The clerk of ${provider} is not in the slot`);
    }

    return () => {
      recorder.require(TypeScriptSlotConsumer.isEmpty(clerk), "services.slot.host-detach", "input-output");
      clerk.release();
    };
  }
}
