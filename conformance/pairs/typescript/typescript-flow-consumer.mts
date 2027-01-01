import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { Buyer, BuyerPage, Level } from "../generated/js/pairs.mjs";
import type { FlowPartner } from "../generated/js/pairs.mjs";

import { TypeScriptEquality } from "./typescript-equality.mjs";
import { TypeScriptModelPartner } from "./typescript-model-partner.mjs";
import type { Outcome } from "./typescript-model-partner.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// A loop over a stream asks for this many items at a time.
const streamWindow = 16;

// Awaits the operations and reads the streams of a partner from TypeScript and records each passed case.
export class TypeScriptFlowConsumer {
    readonly partner: FlowPartner;
    readonly recorder: TypeScriptRecorder;

    constructor(partner: FlowPartner, recorder: TypeScriptRecorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    async verify(): Promise<void> {
        await this.verifyCategories();
        await this.verifyCompletion();
        await this.verifyCancellation();
        await this.verifyEnds();
        await this.verifyDemand();
    }

    async verifyCategories(): Promise<void> {
        const partner = this.partner;
        const rules = new TypeScriptModelPartner();
        const names = ["a", "b"];
        const page = new BuyerPage([new Buyer("a", Level.Low)], 41);
        const outcome: Outcome = { ok: true, value: "fine" };
        const values = (await partner.answerCount(5)) === 6 && TypeScriptEquality.same(await partner.answerNames(names), rules.nextNames(names)) && TypeScriptEquality.same(await partner.answerPage(page), rules.nextPage(page));
        const notes = (await partner.answerNote(null)) === "found" && (await partner.answerNote("found")) === null;
        const wrapped = TypeScriptEquality.same(await partner.answerOutcome(outcome), rules.nextOutcome(outcome));
        const counter = await partner.answerCounter("late");
        const step = await partner.answerStep(30);
        await partner.answerNothing();
        this.requireAsync(values && notes && wrapped && counter.add(6) === 6 && step(3) === 33, "every-return-category");
    }

    async verifyCompletion(): Promise<void> {
        this.requireAsync((await this.partner.answerAtOnce(7)) === 7, "inline-completion");
        let settled = false;
        const delayed = this.partner.answerWhenOpen(8).finally(() => {
            settled = true;
        });
        await TypeScriptRecorder.pause(20);
        const early = settled;
        this.partner.open();
        this.requireAsync(!early && (await delayed) === 8, "delayed-completion");
        this.requireAsync((await TypeScriptRecorder.asyncFailure(this.partner.fail())) === PolyGlueStatus.ProviderFailed, "error");
    }

    // The aborted call ends for its caller with the reason of the signal, and the partner ends the work itself.
    async verifyCancellation(): Promise<void> {
        const controller = new AbortController();
        const endless: Promise<unknown> = this.partner.runEndlessly({ signal: controller.signal }).catch((error: unknown) => error);
        const started = await TypeScriptRecorder.becomes(() => this.partner.isRunning());
        controller.abort();
        const reason = await endless;
        this.partner.stop();
        const stopped = await TypeScriptRecorder.becomes(() => !this.partner.isRunning());
        this.requireAsync(started && reason === controller.signal.reason && stopped, "cancellation");
    }

    async verifyEnds(): Promise<void> {
        const numbers = await Array.fromAsync(this.partner.streamNumbers(100));
        const expected = Array.from({ length: 100 }, (_, index) => index);
        this.requireStream(TypeScriptEquality.same(numbers, expected), "ordering");
        const items: number[] = [];
        const status = await TypeScriptRecorder.asyncFailure(TypeScriptFlowConsumer.collect(this.partner.streamAndFail(), items));
        this.requireStream(TypeScriptEquality.same(items, [0, 1].slice(0, items.length)) && status === PolyGlueStatus.ProviderFailed, "terminal-state");
    }

    // The loop asks for a window of numbers, so the partner stops at most two numbers after that window, whatever time the reader takes.
    async verifyDemand(): Promise<void> {
        const items: number[] = [];
        let close = true;
        let streamed = false;

        for await (const number of this.partner.streamEndlessly()) {
            items.push(number);
            await TypeScriptRecorder.pause(30);
            close = close && this.partner.producedCount() <= streamWindow + 2;

            if (items.length === 6) {
                streamed = this.partner.isStreaming();
                break;
            }
        }

        this.requireStream(close, "backpressure");
        this.requireStream(TypeScriptEquality.same(items, [0, 1, 2, 3, 4, 5]), "slow-consumer");
        this.requireStream(streamed && (await TypeScriptRecorder.becomes(() => !this.partner.isStreaming())), "cancellation");
    }

    static async collect(stream: AsyncIterable<number>, items: number[]): Promise<void> {
        for await (const item of stream) {
            items.push(item);
        }
    }

    requireAsync(condition: boolean, name: string): void {
        this.recorder.require(condition, `async.async.${name}`, "async");
    }

    requireStream(condition: boolean, name: string): void {
        this.recorder.require(condition, `streams.stream.${name}`, "callback-and-stream");
    }
}
