import { receive } from "./calls.mjs";
import { providerFailure } from "./failure.mjs";
import { currentHost } from "./javascript-host.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { Reference } from "./reference.mjs";
import { typeOf } from "./type-registry.mjs";
import { Writer } from "./writer.mjs";

// The items a reader asks for ahead, and the ones that wait in a stream of JavaScript.
const window = 16;

function ready(kind, token) {
    return new Promise((resolve) => currentHost().watch(kind, token, resolve));
}

// Reads the items of a stream of native code in order.
class StreamReader {
    #type;
    #subscription;
    #credits = 0;
    #steps = Promise.resolve();
    #stop;
    #stopped = new Promise((resolve) => (this.#stop = resolve));

    constructor(type, source) {
        this.#type = type;
        this.#subscription = Reference.keep("stream", currentHost().subscribe(source));
        this.#subscription.bind(this);
    }

    [Symbol.asyncIterator]() {
        return this;
    }

    // A step waits for the one before it, so items keep their order when the app asks for several at once.
    next() {
        const step = this.#steps.then(() => this.#step());
        this.#steps = step.catch(() => undefined);
        return step;
    }

    // Ending a loop early cancels the stream and ends the steps that still wait.
    async return() {
        if (this.#subscription !== null) {
            currentHost().cancelStream(this.#subscription.token);
            this.#finish();
        }

        return { done: true, value: undefined };
    }

    async #step() {
        while (this.#subscription !== null) {
            try {
                if (this.#credits === 0) {
                    currentHost().request(this.#subscription.token, window);
                    this.#credits = window;
                }

                const block = currentHost().next(this.#subscription.token);

                if (block === null) {
                    this.#finish();
                } else if (block !== undefined) {
                    this.#credits -= 1;
                    return { done: false, value: receive(block, this.#type) };
                } else {
                    await Promise.race([ready("item", this.#subscription.token), this.#stopped]);
                }
            } catch (error) {
                this.#finish();
                throw error;
            }
        }

        return { done: true, value: undefined };
    }

    #finish() {
        this.#subscription?.release();
        this.#subscription = null;
        this.#stop();
    }
}

// Sends the items of an async iterable of JavaScript to native code. The iterable starts its work when a reader asks for the first item.
async function pump(type, producer, iterator) {
    const host = currentHost();
    const left = ready("departure", producer).then((signaled) => (signaled ? null : new Promise(() => {})));
    // The iterator still has work to end: nobody asked it, or it waits for an item or gave one.
    let open = true;

    try {
        while ((await Promise.race([ready("demand", producer), left])) !== null) {
            const item = await Promise.race([iterator.next(), left]);

            if (item === null) {
                break;
            }

            if (item.done) {
                open = false;
                host.endStream(producer);
                break;
            }

            while (!Writer.write((writer) => type.write(writer, item.value), (block) => host.offer(producer, block))) {
                await ready("demand", producer);
            }
        }
    } catch (error) {
        end(host, producer, error);
    } finally {
        host.release("stream", producer);

        // An iterator that did not finish runs its cleanup now, as when a loop over it ends early. The stream is over, so nobody hears of a failure in it.
        if (open) {
            await Promise.resolve(iterator.return?.()).catch(() => undefined);
        }
    }
}

// A reader that left already ended the stream, which then takes no failure.
function end(host, producer, error) {
    try {
        host.failStream(producer, providerFailure(error));
    } catch {
        // Nobody reads the stream any more.
    }
}

export function stream(element) {
    const type = typeOf(element);
    return Object.freeze({
        write(writer, value) {
            const iterator = value?.[Symbol.asyncIterator]?.();

            if (typeof iterator?.next !== "function") {
                throw new TypeError("Expected an async iterable");
            }

            const { producer, source } = currentHost().createStream(window);
            void pump(type, producer, iterator);
            writer.move(source);
        },
        // The stream belongs to its reader. It has one subscription, which its first loop opens.
        read(reader) {
            const source = reader.keep(Reference.keep("stream", reader.token()));
            return source.bind({
                [Symbol.asyncIterator]: () => new StreamReader(type, source.token),
            });
        },
    });
}
