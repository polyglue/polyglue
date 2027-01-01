import { PolyGlue, ServiceRegistry } from "../generated/support/wasm/polyglue.mjs";
import { BufferPartner, Clerk, FlowPartner, ModelPartner, ObjectPartner, Partner, Roster, SlotPartner, StampPartner, TravelPartner } from "../generated/js/pairs.mjs";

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
        TypeScriptConsumer.verify(TypeScriptHost.reach(provider, Partner, Roster.find(provider)), recorder);
        TypeScriptStampConsumer.verify(TypeScriptHost.reach(provider, StampPartner, Roster.findStamps(provider)), recorder);
        new TypeScriptModelConsumer(TypeScriptHost.reach(provider, ModelPartner, Roster.findModels(provider)), recorder).verify();
        new TypeScriptObjectConsumer(TypeScriptHost.reach(provider, ObjectPartner, Roster.findObjects(provider)), recorder).verify();
        await new TypeScriptFlowConsumer(TypeScriptHost.reach(provider, FlowPartner, Roster.findFlows(provider)), recorder).verify();
        await new TypeScriptBufferConsumer(TypeScriptHost.reach(provider, BufferPartner, Roster.findBuffers(provider)), recorder).verify();
        new TypeScriptSlotConsumer(TypeScriptHost.reach(provider, SlotPartner, Roster.findSlots(provider)), recorder).verify();
        await new TypeScriptTravelConsumer(TypeScriptHost.reach(provider, TravelPartner, Roster.findTravels(provider)), recorder).verify();
    }

    // An object of the page comes back as itself, so the calls to the other script go through a service, which reaches it through the app binary.
    private static reach<Service extends object>(provider: string, type: abstract new () => Service, partner: Service): Service {
        if (provider !== "javascript") {
            return partner;
        }

        ServiceRegistry.set(type, partner);
        return ServiceRegistry.get(type);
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
            PolyGlue.release(clerk);
        };
    }
}
