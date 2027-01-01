import { PolyGlue, PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";

import { JavaScriptCounter } from "./javascript-counter.mjs";
import { JavaScriptNamedCounter } from "./javascript-named-counter.mjs";

// The partner that JavaScript implements for interface references and callbacks.
export class JavaScriptObjectPartner {
    #kept = null;
    #late = null;

    createCounter(label, start) {
        return new JavaScriptCounter(label, start);
    }

    createNamed(label, owner) {
        return new JavaScriptNamedCounter(label, owner);
    }

    echoCounter(counter) {
        return counter;
    }

    echoNamed(counter) {
        return counter;
    }

    useCounter(counter, amount) {
        return [counter.label(), counter.add(amount)].join(":");
    }

    useNamed(counter, amount) {
        return [counter.label(), counter.owner(), counter.add(amount)].join(":");
    }

    callScoped(step) {
        this.#late = step;
        return [1, 2, 3].reduce((sum, value) => sum + step(value), 0);
    }

    refusesLateStep() {
        return JavaScriptObjectPartner.#refuses(this.#late);
    }

    keep(step) {
        this.#kept = step;
    }

    callKept(value) {
        return this.#kept(value);
    }

    // A function of the web app has nothing to release.
    forget() {
        PolyGlue.release(this.#kept);
        this.#kept = null;
    }

    createStep(amount) {
        return (value) => value + amount;
    }

    static #refuses(step) {
        try {
            step(1);
            return false;
        } catch (error) {
            return Object.values(PolyGlueStatus).includes(error.status);
        }
    }
}
