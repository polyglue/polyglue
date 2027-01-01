import { NamedCounter } from "../generated/js/pairs.mjs";
import type { ObjectPartner, Step } from "../generated/js/pairs.mjs";

import { TypeScriptCounter } from "./typescript-counter.mjs";
import { TypeScriptNamedCounter } from "./typescript-named-counter.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// Exchanges objects and callbacks with a partner from TypeScript and records each passed case.
export class TypeScriptObjectConsumer {
    readonly partner: ObjectPartner;
    readonly recorder: TypeScriptRecorder;

    constructor(partner: ObjectPartner, recorder: TypeScriptRecorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    verify(): void {
        this.verifyOwnObjects();
        this.verifyCreatedObjects();
        this.verifyInheritance();
        this.verifyCallbacks();
    }

    // The caller implements these counters and the partner uses them.
    verifyOwnObjects(): void {
        const own = new TypeScriptCounter("till", 5);
        const other = new TypeScriptCounter("door", 50);
        this.requireInput(this.partner.useCounter(own, 2) === "till:7", "both-directions");
        this.requireInput(own.total === 7 && other.total === 50, "identity");
        const echoed = this.partner.echoCounter(own);
        this.requireRoundTrip(echoed.add(3) === 10 && own.total === 10 && other.total === 50, "identity");
    }

    // The partner implements these counters and the caller uses them.
    verifyCreatedObjects(): void {
        const first = this.partner.createCounter("one", 1);
        const second = this.partner.createCounter("two", 100);
        this.requireInput(first.label() === "one" && second.label() === "two", "factory");
        this.requireInput(first.add(1) === 2 && second.add(1) === 101 && first.add(1) === 3, "multiple-objects");
        this.requireRoundTrip(this.partner.echoCounter(first).add(1) === 4 && first.add(1) === 5, "factory");
        this.requireRoundTrip(this.partner.echoCounter(second).add(1) === 102 && first.add(1) === 6, "multiple-objects");
        this.requireRoundTrip(this.partner.useCounter(first, 4) === "one:10" && first.add(1) === 11, "both-directions");
    }

    // A derived counter returns as its base, and it is still an instance of the derived interface.
    verifyInheritance(): void {
        const own = new TypeScriptNamedCounter("desk", "Ana");
        this.requireInput(this.partner.useNamed(own, 4) === "desk:Ana:4" && own.add(1) === 5, "inheritance");
        const created = this.partner.createNamed("safe", "Bia");
        const echoed = this.partner.echoNamed(created);
        const shared = echoed.add(6) === 6 && created.add(1) === 7;
        const owner = echoed instanceof NamedCounter ? echoed.owner() : "";
        const plain = this.partner.createCounter("one", 1) instanceof NamedCounter;
        this.requireRoundTrip(shared && owner === "Bia" && !plain, "inheritance");
    }

    verifyCallbacks(): void {
        let calls = 0;
        const step: Step = (value) => {
            calls += 1;
            return value + 10;
        };
        this.requireCallback(this.partner.callScoped(step) === 36 && calls === 3 && this.partner.refusesLateStep() && calls === 3, "scoped");
        this.partner.keep(step);
        const kept = this.partner.callKept(7) === 17 && calls === 4;
        this.partner.forget();
        const forgotten = TypeScriptRecorder.failure(() => this.partner.callKept(7)) !== "ok";
        this.requireCallback(kept && forgotten && calls === 4, "retained");
        const created = this.partner.createStep(20);
        this.requireCallback(created(2) === 22 && this.partner.callScoped(created) === 66, "return-values");
    }

    requireInput(condition: boolean, name: string): void {
        this.recorder.require(condition, `interfaces.interface.${name}`, "input-output");
    }

    requireRoundTrip(condition: boolean, name: string): void {
        this.recorder.require(condition, `interfaces.interface.${name}`, "round-trip");
    }

    requireCallback(condition: boolean, name: string): void {
        this.recorder.require(condition, `callbacks.callback.${name}`, "callback-and-stream");
    }
}
