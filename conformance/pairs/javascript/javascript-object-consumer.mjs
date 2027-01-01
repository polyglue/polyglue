import { PolyGlue, PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { NamedCounter } from "../generated/js/pairs.mjs";

import { JavaScriptCounter } from "./javascript-counter.mjs";
import { JavaScriptNamedCounter } from "./javascript-named-counter.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";

// Exchanges objects and callbacks with a partner from JavaScript and records each passed case.
export class JavaScriptObjectConsumer {
    constructor(partner, recorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    async verify() {
        this.verifyOwnObjects();
        this.verifyCreatedObjects();
        this.verifyInheritance();
        await this.verifyCallbacks();
    }

    // The caller implements these counters and the partner uses them.
    verifyOwnObjects() {
        const till = new JavaScriptCounter("till", 30);
        const door = new JavaScriptCounter("door", 70);
        this.requireInput(this.partner.useCounter(till, 3) === "till:33", "both-directions");
        this.requireInput(till.total === 33 && door.total === 70, "identity");
        const echoed = this.partner.echoCounter(till);
        this.requireRoundTrip(echoed.add(7) === 40 && till.total === 40 && door.total === 70, "identity");
    }

    // The partner implements these counters and the caller uses them.
    verifyCreatedObjects() {
        const counters = [10, 200].map((start) => this.partner.createCounter(`from ${start}`, start));
        const [low, high] = counters;
        this.requireInput(low.label() === "from 10" && high.label() === "from 200", "factory");
        this.requireInput(low.add(5) === 15 && high.add(5) === 205 && low.add(5) === 20, "multiple-objects");
        this.requireRoundTrip(this.partner.echoCounter(low).add(1) === 21 && low.add(1) === 22, "factory");
        this.requireRoundTrip(this.partner.echoCounter(high).add(1) === 206 && low.add(1) === 23, "multiple-objects");
        this.requireRoundTrip(this.partner.useCounter(low, 7) === "from 10:30" && low.add(1) === 31, "both-directions");
        counters.forEach((counter) => PolyGlue.release(counter));
    }

    // A derived counter returns as its base, and it is still an instance of the derived interface.
    verifyInheritance() {
        const desk = new JavaScriptNamedCounter("desk", "Eva");
        this.requireInput(this.partner.useNamed(desk, 8) === "desk:Eva:8" && desk.total === 8, "inheritance");
        const safe = this.partner.createNamed("safe", "Leo");
        const base = this.partner.echoNamed(safe);
        const shared = base.add(2) === 2 && safe.add(2) === 4;
        const plain = this.partner.createCounter("plain", 0);
        this.requireRoundTrip(shared && base instanceof NamedCounter && base.owner() === "Leo" && !(plain instanceof NamedCounter), "inheritance");
    }

    async verifyCallbacks() {
        const values = [];
        const step = (value) => values.push(value) && value * 2;
        const scoped = this.partner.callScoped(step) === 12 && this.partner.refusesLateStep();
        this.requireCallback(scoped && values.join() === "1,2,3", "scoped");
        this.partner.keep(step);
        const kept = this.partner.callKept(9) === 18;
        this.partner.forget();
        const forgotten = await JavaScriptRecorder.failure(() => this.partner.callKept(9));
        this.requireCallback(kept && forgotten !== PolyGlueStatus.Ok && values.join() === "1,2,3,9", "retained");
        const created = this.partner.createStep(-3);
        this.requireCallback(created(10) === 7 && this.partner.callScoped(created) === -3, "return-values");
    }

    requireInput(condition, name) {
        this.recorder.require(condition, "interfaces.interface." + name, "input-output");
    }

    requireRoundTrip(condition, name) {
        this.recorder.require(condition, "interfaces.interface." + name, "round-trip");
    }

    requireCallback(condition, name) {
        this.recorder.require(condition, "callbacks.callback." + name, "callback-and-stream");
    }
}
