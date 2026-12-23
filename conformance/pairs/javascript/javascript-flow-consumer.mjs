import { Buyer, Level, PageBuyer, PolyGlueStatus } from "pairs";

import { JavaScriptEquality } from "./javascript-equality.mjs";
import { JavaScriptModelPartner } from "./javascript-model-partner.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";

// A stream that is read asks for this many items at a time.
const streamWindow = 16;

// Awaits the operations and reads the streams of a partner from JavaScript and records each passed case.
export class JavaScriptFlowConsumer {
  constructor(partner, recorder) {
    this.partner = partner;
    this.recorder = recorder;
  }

  async verify() {
    await this.verifyCategories();
    await this.verifyCompletion();
    await this.verifyCancellation();
    await this.verifyEnds();
    await this.verifyDemand();
  }

  // The calls run together, and each promise gets its own answer.
  async verifyCategories() {
    const { partner } = this;
    const rules = new JavaScriptModelPartner();
    const names = ["x", "y", "z"];
    const page = new PageBuyer([new Buyer("Rui", Level.High)], 7);
    const outcome = { ok: false, error: Level.High };
    const answers = await Promise.all([partner.answerCount(41), partner.answerNames(names), partner.answerPage(page), partner.answerNote("found"), partner.answerNote(null), partner.answerOutcome(outcome), partner.answerNothing()]);
    const expected = [42, rules.nextNames(names), rules.nextPage(page), null, "found", rules.nextOutcome(outcome), undefined];
    const [counter, step] = await Promise.all([partner.answerCounter("late"), partner.answerStep(100)]);
    const references = counter.label() === "late" && counter.add(4) === 4 && step(11) === 111;
    this.requireAsync(JavaScriptEquality.sameItems(answers, expected) && references, "every-return-category");
  }

  async verifyCompletion() {
    this.requireAsync((await this.partner.answerAtOnce(-7)) === -7, "inline-completion");
    const delayed = this.partner.answerWhenOpen(80);
    const first = await Promise.race([delayed, JavaScriptRecorder.turn(20)]);
    this.partner.open();
    this.requireAsync(first === undefined && (await delayed) === 80, "delayed-completion");
    this.requireAsync((await JavaScriptRecorder.failure(() => this.partner.fail())) === PolyGlueStatus.ProviderFailed, "error");
  }

  // Aborting the signal ends the call for its caller and the work of the provider.
  async verifyCancellation() {
    const controller = new AbortController();
    const status = JavaScriptRecorder.failure(() => this.partner.runEndlessly(controller.signal));
    const started = await JavaScriptRecorder.becomes(() => this.partner.isRunning());
    controller.abort();
    const cancelled = (await status) === PolyGlueStatus.Cancelled;
    this.requireAsync(started && cancelled && (await JavaScriptRecorder.becomes(() => !this.partner.isRunning())), "cancellation");
  }

  async verifyEnds() {
    let next = 0;

    for await (const number of this.partner.streamNumbers(100)) {
      next = number === next ? next + 1 : NaN;
    }

    this.requireStream(next === 100, "ordering");
    const broken = this.partner.streamAndFail()[Symbol.asyncIterator]();
    const items = [];
    const read = async () => {
      for (let item = await broken.next(); !item.done; item = await broken.next()) {
        items.push(item.value);
      }
    };
    const status = await JavaScriptRecorder.failure(read);
    const after = await broken.next();
    this.requireStream(["", "0", "0,1"].includes(items.join()) && status === PolyGlueStatus.ProviderFailed && after.done, "terminal-state");
  }

  // The reader asks for a window of numbers, so the partner stops at most two numbers after that window, whatever time the reader takes.
  async verifyDemand() {
    const numbers = this.partner.streamEndlessly()[Symbol.asyncIterator]();
    const items = [];
    const counts = [];

    while (items.length < 6) {
      items.push((await numbers.next()).value);
      await JavaScriptRecorder.turn(30);
      counts.push(this.partner.producedCount());
    }

    this.requireStream(Math.max(...counts) <= streamWindow + 2, "backpressure");
    this.requireStream(items.join() === "0,1,2,3,4,5", "slow-consumer");
    const streamed = this.partner.isStreaming();
    await numbers.return();
    this.requireStream(streamed && (await JavaScriptRecorder.becomes(() => !this.partner.isStreaming())), "cancellation");
  }

  requireAsync(condition, name) {
    this.recorder.require(condition, "async.async." + name, "async");
  }

  requireStream(condition, name) {
    this.recorder.require(condition, "streams.stream." + name, "callback-and-stream");
  }
}
