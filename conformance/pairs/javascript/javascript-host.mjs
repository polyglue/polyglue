import { ServiceRegistry } from "../generated/support/wasm/polyglue.mjs";
import { BufferPartner, Clerk, FlowPartner, ModelPartner, ObjectPartner, Partner, Roster, SlotPartner, StampPartner, TravelPartner } from "../generated/js/pairs.mjs";

import { JavaScriptBufferConsumer } from "./javascript-buffer-consumer.mjs";
import { JavaScriptBufferPartner } from "./javascript-buffer-partner.mjs";
import { JavaScriptConsumer } from "./javascript-consumer.mjs";
import { JavaScriptFlowConsumer } from "./javascript-flow-consumer.mjs";
import { JavaScriptFlowPartner } from "./javascript-flow-partner.mjs";
import { JavaScriptModelConsumer } from "./javascript-model-consumer.mjs";
import { JavaScriptModelPartner } from "./javascript-model-partner.mjs";
import { JavaScriptObjectConsumer } from "./javascript-object-consumer.mjs";
import { JavaScriptObjectPartner } from "./javascript-object-partner.mjs";
import { JavaScriptPartner } from "./javascript-partner.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";
import { JavaScriptSlotConsumer } from "./javascript-slot-consumer.mjs";
import { JavaScriptSlotPartner } from "./javascript-slot-partner.mjs";
import { JavaScriptStampConsumer } from "./javascript-stamp-consumer.mjs";
import { JavaScriptStampPartner } from "./javascript-stamp-partner.mjs";
import { JavaScriptTravelConsumer } from "./javascript-travel-consumer.mjs";
import { JavaScriptTravelPartner } from "./javascript-travel-partner.mjs";

// JavaScript as one host of the page or process, whose runner calls each action with the name of a host.
export class JavaScriptHost {
    static join(host) {
        Roster.join(host, new JavaScriptPartner());
        Roster.joinBuffers(host, new JavaScriptBufferPartner());
        Roster.joinFlows(host, new JavaScriptFlowPartner());
        Roster.joinModels(host, new JavaScriptModelPartner());
        Roster.joinObjects(host, new JavaScriptObjectPartner());
        Roster.joinSlots(host, new JavaScriptSlotPartner());
        Roster.joinStamps(host, new JavaScriptStampPartner());
        Roster.joinTravels(host, new JavaScriptTravelPartner());
    }

    static async verify(provider) {
        const recorder = new JavaScriptRecorder(provider);
        await JavaScriptConsumer.verify(JavaScriptHost.#reach(provider, Partner, Roster.find(provider)), recorder);
        await new JavaScriptBufferConsumer(JavaScriptHost.#reach(provider, BufferPartner, Roster.findBuffers(provider)), recorder).verify();
        await new JavaScriptFlowConsumer(JavaScriptHost.#reach(provider, FlowPartner, Roster.findFlows(provider)), recorder).verify();
        await JavaScriptModelConsumer.verify(JavaScriptHost.#reach(provider, ModelPartner, Roster.findModels(provider)), recorder);
        await new JavaScriptObjectConsumer(JavaScriptHost.#reach(provider, ObjectPartner, Roster.findObjects(provider)), recorder).verify();
        await new JavaScriptSlotConsumer(JavaScriptHost.#reach(provider, SlotPartner, Roster.findSlots(provider)), recorder).verify();
        await JavaScriptStampConsumer.verify(JavaScriptHost.#reach(provider, StampPartner, Roster.findStamps(provider)), recorder);
        await new JavaScriptTravelConsumer(JavaScriptHost.#reach(provider, TravelPartner, Roster.findTravels(provider)), recorder).verify();
    }

    // An object of the page comes back as itself, so the calls to the other script go through a service, which reaches it through the app binary.
    static #reach(provider, type, partner) {
        if (provider !== "typescript") {
            return partner;
        }

        ServiceRegistry.set(type, partner);
        return ServiceRegistry.get(type);
    }

    // Calls the clerk of a host before it detaches, and returns the check that finds the slot empty after that.
    static meet(provider) {
        const clerk = ServiceRegistry.get(Clerk);

        if (clerk.name() !== provider + ":9") {
            throw new Error(`The clerk of ${provider} is not in the slot`);
        }

        return async () => new JavaScriptRecorder(provider).require(await JavaScriptSlotConsumer.isEmpty(clerk), "services.slot.host-detach", "input-output");
    }
}
