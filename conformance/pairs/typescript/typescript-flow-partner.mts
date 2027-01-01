import { FlowPartner } from "../generated/js/pairs.mjs";
import type { BuyerPage, Counter, Step } from "../generated/js/pairs.mjs";

import { TypeScriptCounter } from "./typescript-counter.mjs";
import { TypeScriptGate } from "./typescript-gate.mjs";
import { TypeScriptModelPartner } from "./typescript-model-partner.mjs";
import type { Outcome } from "./typescript-model-partner.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// The partner that TypeScript implements for async operations and streams. Its promises and generators run on the event loop.
export class TypeScriptFlowPartner extends FlowPartner {
    readonly models = new TypeScriptModelPartner();
    readonly gate = new TypeScriptGate();
    produced = 0;
    finish: ((answer: number) => void) | null = null;
    streaming = false;

    async answerCount(value: number): Promise<number> {
        await TypeScriptRecorder.pause(1);
        return value + 1;
    }

    async answerNames(value: ReadonlyArray<string>): Promise<ReadonlyArray<string>> {
        await TypeScriptRecorder.pause(1);
        return this.models.nextNames(value);
    }

    async answerPage(value: BuyerPage): Promise<BuyerPage> {
        await TypeScriptRecorder.pause(1);
        return this.models.nextPage(value);
    }

    async answerNote(value: string | null): Promise<string | null> {
        await TypeScriptRecorder.pause(1);
        return this.models.nextNote(value);
    }

    async answerOutcome(value: Outcome): Promise<Outcome> {
        await TypeScriptRecorder.pause(1);
        return this.models.nextOutcome(value);
    }

    async answerCounter(label: string): Promise<Counter> {
        await TypeScriptRecorder.pause(1);
        return new TypeScriptCounter(label, 0);
    }

    async answerStep(amount: number): Promise<Step> {
        await TypeScriptRecorder.pause(1);
        return (value) => value + amount;
    }

    async answerNothing(): Promise<void> {
        await TypeScriptRecorder.pause(1);
    }

    // The page has one thread, so no other one can call the step.
    async callFromThread(): Promise<number> {
        throw new Error("The TypeScript partner has no other thread");
    }

    async answerAtOnce(value: number): Promise<number> {
        return value;
    }

    async answerWhenOpen(value: number): Promise<number> {
        await this.gate.passed();
        return value;
    }

    open(): void {
        this.gate.open();
    }

    async fail(): Promise<number> {
        await TypeScriptRecorder.pause(1);
        throw new Error("The TypeScript partner fails");
    }

    runEndlessly(): Promise<number> {
        return new Promise((resolve) => {
            this.finish = resolve;
        });
    }

    stop(): void {
        this.finish?.(0);
        this.finish = null;
    }

    isRunning(): boolean {
        return this.finish !== null;
    }

    async *streamNumbers(count: number): AsyncGenerator<number> {
        for (let number = 0; number < count; ++number) {
            yield number;
        }
    }

    streamEndlessly(): AsyncIterable<number> {
        this.produced = 0;
        this.streaming = true;
        return this.endlessNumbers();
    }

    isStreaming(): boolean {
        return this.streaming;
    }

    producedCount(): number {
        return this.produced;
    }

    async *streamAndFail(): AsyncGenerator<number> {
        yield 0;
        yield 1;
        throw new Error("The TypeScript partner fails");
    }

    async *endlessNumbers(): AsyncGenerator<number> {
        try {
            for (;;) {
                yield this.produced;
                this.produced += 1;
            }
        } finally {
            this.streaming = false;
        }
    }
}
