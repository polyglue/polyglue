import { currentHost } from "./javascript-host.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";

const references = new WeakMap();

// Releases what a reference names once the garbage collector collected its object. The collector has nobody to report a failure to.
const collected = new FinalizationRegistry((reference) => {
    try {
        reference.release();
    } catch {
        // Native code already ended the owner.
    }
});

// An owner in native code that one JavaScript object stands for.
export class Reference {
    #kind;
    #token;

    constructor(kind, token) {
        this.#kind = kind;
        this.#token = token;
    }

    // Keeps an owner for an object, so a use after JavaScript closed fails.
    static keep(kind, token) {
        const reference = new Reference(kind, token);

        try {
            currentHost().hold(token);
        } catch (error) {
            reference.release();
            throw error;
        }

        return reference;
    }

    // The reference behind an object, or undefined for one that JavaScript implements.
    static of(object) {
        return references.get(object);
    }

    get token() {
        if (this.#token === null) {
            throw new PolyGlueError(PolyGlueStatus.StaleHandle);
        }

        return this.#token;
    }

    // Ties the reference to its object, which releases it when it is collected.
    bind(object) {
        references.set(object, this);
        collected.register(object, this);
        return object;
    }

    // Releases the owner once. A later use fails as a stale handle.
    release() {
        const token = this.#token;

        if (token !== null) {
            this.#token = null;
            currentHost().release(this.#kind, token);
        }
    }

    // Leaves the owner to whoever lent it, so a later use fails as a stale handle.
    forget() {
        this.#token = null;
    }
}
