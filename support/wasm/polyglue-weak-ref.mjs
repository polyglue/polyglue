import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";

// Only the support code creates PolyGlueWeakRef. Every module of an app has its own support copy, so the first one defines the class for all of them, the states live on the global object and a weak reference from one module crosses through another.
const classKey = globalThis.Symbol.for("polyglue.weak-class");
const creation = globalThis.Symbol.for("polyglue.weak-creation");
const statesKey = globalThis.Symbol.for("polyglue.weak");
globalThis[statesKey] ??= new globalThis.WeakMap();
const states = globalThis[statesKey];
const emptyWords = globalThis.Object.freeze([0n, 0n, 0n, 0n]);

function stateOf(value) {
    const state = states.get(value);

    if (state === undefined) {
        throw new globalThis.TypeError("Expected a PolyGlueWeakRef");
    }

    return state;
}

/**
 * Names an implementation without keeping it alive. lock() returns the implementation while some owner still holds it, or null after its last owner has gone.
 *
 * The garbage collector releases the weak ticket when nothing uses this object. Call release() to free it at once, which never affects the implementation.
 */
globalThis[classKey] ??= class PolyGlueWeakRef {
    constructor(key, bridge, token, open) {
        if (key !== creation) {
            throw new globalThis.TypeError("Create a PolyGlueWeakRef with the weaken function of an interface");
        }

        states.set(this, { bridge, token, open });
        globalThis.Object.freeze(this);
    }

    /** Whether this reference names no implementation at all. */
    get isEmpty() {
        return stateOf(this).token === null;
    }

    /** The implementation while it lives, or null after its last owner has gone. */
    lock() {
        const { bridge, token, open } = stateOf(this);

        if (token === null) {
            return null;
        }

        const owner = bridge.upgradeWeak(token);
        return owner === null ? null : open(bridge, owner);
    }

    /** Releases the weak ticket at once. A second call does nothing, and the implementation is not affected. */
    release() {
        stateOf(this).token?.release();
    }
};

export const PolyGlueWeakRef = globalThis[classKey];

// A weak reference to the implementation an owning token names. Generated code calls it from the weaken function of an interface.
export function weakenReference(bridge, token, open) {
    return new PolyGlueWeakRef(creation, bridge, bridge.weaken(token), open);
}

// Takes the weak ticket native code transferred to a caller, or retains the one it lent a JavaScript implementation, as the exchange of the call decides. Generated code calls it.
export function receiveWeak(exchange, words, offset, open) {
    const ticket = words.subarray(offset, offset + 4);
    const token = exchange.implementation ? exchange.bridge.retainWeak(ticket) : exchange.bridge.adoptWeak(ticket);
    return new PolyGlueWeakRef(creation, exchange.bridge, token, open);
}

// The words of a weak ticket a caller lends for the call, or of a new ticket a JavaScript implementation hands its native caller, as the exchange of the call decides. An empty reference crosses as an empty ticket. Generated code calls it.
export function sendWeak(exchange, value) {
    const { bridge, token } = stateOf(value);

    if (token === null) {
        return emptyWords;
    }

    if (bridge !== exchange.bridge) {
        throw new PolyGlueError(PolyGlueStatus.InvalidOrigin);
    }

    return exchange.implementation ? bridge.transfer(bridge.retainWeakCopy(bridge.words(token))) : bridge.words(token);
}

// Checks that a record field holds a PolyGlueWeakRef, so a wrong value fails when the record is built. Generated code calls it.
export function requireWeak(value) {
    stateOf(value);
    return value;
}
