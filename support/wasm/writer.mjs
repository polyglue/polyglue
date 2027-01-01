import { currentHost } from "./javascript-host.mjs";
import { numberBytes } from "./reader.mjs";

const viewBytes = 16;

// Releases the source of a stream that native code may have taken over before the call failed.
function discard(source) {
    try {
        currentHost().release("stream", source);
    } catch {
        // Native code owns it already.
    }
}

// Writes values into a block for native code and keeps what they lend until the block was read.
export class Writer {
    #bytes = new Uint8Array(64);
    #numbers = new DataView(this.#bytes.buffer);
    #size = 0;
    #lent = [];
    #moved = [];
    #views = [];

    // Runs a call with the block, and then releases what the block lent.
    static write(fill, use) {
        const writer = new Writer();

        try {
            fill(writer);
            return writer.#borrow(0, use);
        } catch (error) {
            writer.#moved.forEach(discard);
            throw error;
        } finally {
            for (const [kind, token] of writer.#lent) {
                currentHost().release(kind, token);
            }
        }
    }

    // Opens the shared bytes that the block names one after the other, so native code reaches them during the call.
    #borrow(index, use) {
        if (index === this.#views.length) {
            return use(this.#bytes.slice(0, this.#size));
        }

        const { token, writable, position } = this.#views[index];
        return currentHost().borrowData(token, writable, (view) => {
            this.#bytes.set(view, position);
            return this.#borrow(index + 1, use);
        });
    }

    number(kind, value) {
        const start = this.#reserve(numberBytes[kind]);
        this.#numbers[`set${kind}`](start, value, true);
    }

    count(value) {
        this.number("Uint32", value);
    }

    flag(value) {
        this.number("Uint8", value ? 1 : 0);
    }

    bytes(value) {
        const start = this.#reserve(value.length);
        this.#bytes.set(value, start);
    }

    // Writes an owner that JavaScript releases after the call.
    lend(kind, token) {
        this.#lent.push([kind, token]);
        this.bytes(token);
    }

    // Writes the source of a stream, which native code owns once it read the block.
    move(source) {
        this.#moved.push(source);
        this.bytes(source);
    }

    view(token, writable) {
        this.#views.push({ token, writable, position: this.#reserve(viewBytes) });
    }

    // The start of the next bytes, in a buffer that grows when it is full.
    #reserve(size) {
        const start = this.#size;
        this.#size += size;

        if (this.#size > this.#bytes.length) {
            const grown = new Uint8Array(Math.max(this.#size, this.#bytes.length * 2));
            grown.set(this.#bytes);
            this.#bytes = grown;
            this.#numbers = new DataView(grown.buffer);
        }

        return start;
    }
}
