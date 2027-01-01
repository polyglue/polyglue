import { answer, call } from "./calls.mjs";
import { implement } from "./javascript-host.mjs";
import { Reference } from "./reference.mjs";

// How the functions of one callback cross.
export class CallbackType {
    #module;
    #description;

    // The description names the function of the module that calls a callback of native code.
    describe(module, prefix, description) {
        this.#module = module;
        this.prefix = prefix;
        this.#description = description;
    }

    check(value) {
        if (typeof value !== "function") {
            throw new TypeError("Expected a function");
        }

        return value;
    }

    // A function that native code gave goes back as itself, and any other one becomes a callback of native code.
    write(writer, value) {
        const reference = Reference.of(this.check(value));

        if (reference !== undefined) {
            writer.bytes(reference.token);
        } else {
            writer.lend("provider", implement(this, value));
        }
    }

    // The function keeps the callback until it is collected.
    read(reader) {
        const reference = reader.retain("provider", reader.token());
        const callable = (...values) => call(this.#module, this.#description, reference, values);
        return reference.bind(callable);
    }

    dispatch(target, index, block, submit, completion) {
        answer(this.#description, (values) => target(...values), block, submit, completion);
    }
}
