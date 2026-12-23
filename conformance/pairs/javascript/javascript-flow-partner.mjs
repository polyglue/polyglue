import { JavaScriptCounter } from "./javascript-counter.mjs";
import { JavaScriptGate } from "./javascript-gate.mjs";
import { JavaScriptModelPartner } from "./javascript-model-partner.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";

// The partner that JavaScript implements for async operations and streams. Its promises and streams run on the event loop.
export class JavaScriptFlowPartner {
  #models = new JavaScriptModelPartner();
  #gate = new JavaScriptGate();
  #running = false;
  #streaming = false;
  #produced = 0;

  async answerCount(value) {
    await JavaScriptRecorder.turn();
    return value + 1;
  }

  async answerNames(value) {
    await JavaScriptRecorder.turn();
    return this.#models.nextNames(value);
  }

  async answerPage(value) {
    await JavaScriptRecorder.turn();
    return this.#models.nextPage(value);
  }

  async answerNote(value) {
    await JavaScriptRecorder.turn();
    return this.#models.nextNote(value);
  }

  async answerOutcome(value) {
    await JavaScriptRecorder.turn();
    return this.#models.nextOutcome(value);
  }

  async answerCounter(label) {
    await JavaScriptRecorder.turn();
    return new JavaScriptCounter(label, 0);
  }

  async answerStep(amount) {
    await JavaScriptRecorder.turn();
    return (value) => value + amount;
  }

  answerNothing() {
    return JavaScriptRecorder.turn();
  }

  // The page has one thread, so no other one can call the step.
  callFromThread() {
    return Promise.reject(new Error("The JavaScript partner has no other thread"));
  }

  answerAtOnce(value) {
    return Promise.resolve(value);
  }

  answerWhenOpen(value) {
    return this.#gate.passed().then(() => value);
  }

  open() {
    this.#gate.open();
  }

  async fail() {
    await JavaScriptRecorder.turn();
    throw new Error("The JavaScript partner fails");
  }

  // The signal ends the work, and its reason tells the caller that the work was cancelled.
  runEndlessly(signal) {
    this.#running = true;

    return new Promise((_, reject) => {
      const stop = () => {
        this.#running = false;
        reject(signal.reason);
      };

      if (signal.aborted) {
        stop();
      } else {
        signal.addEventListener("abort", stop, { once: true });
      }
    });
  }

  isRunning() {
    return this.#running;
  }

  async *streamNumbers(count) {
    yield* Array(count).keys();
  }

  // The iterator is written by hand, so the reader ends it through its return function.
  streamEndlessly() {
    this.#produced = 0;
    this.#streaming = true;

    const iterator = {
      next: async () => ({ done: false, value: this.#produced++ }),
      return: async () => {
        this.#streaming = false;
        return { done: true, value: undefined };
      },
    };
    return { [Symbol.asyncIterator]: () => iterator };
  }

  isStreaming() {
    return this.#streaming;
  }

  producedCount() {
    return this.#produced;
  }

  async *streamAndFail() {
    yield* [0, 1];
    throw new Error("The JavaScript partner fails");
  }
}
