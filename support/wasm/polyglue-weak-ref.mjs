import { currentHost } from "./javascript-host.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { Reference } from "./reference.mjs";
import { typeOf, typeOfInstance } from "./type-registry.mjs";

// The type that opens the object of each weak reference.
const targets = new WeakMap();

function adopt(value, reference, type) {
    targets.set(value, type);
    return reference.bind(Object.freeze(value));
}

// Names an object without keeping it alive.
export class PolyGlueWeakRef {
    constructor(value) {
        const reference = Reference.of(value);

        // Only an object that native code knows has an owner to weaken.
        if (reference === undefined) {
            throw new PolyGlueError(PolyGlueStatus.InvalidArgument, { operation: "", phase: "call", message: "Only an object from a PolyGlue call can be named by a weak reference" });
        }

        adopt(this, Reference.keep("weak", currentHost().weaken(reference.token)), typeOfInstance(value.constructor));
    }

    lock() {
        const owner = currentHost().upgrade(Reference.of(this).token);
        return owner === null ? null : targets.get(this).open(Reference.keep("provider", owner));
    }

    release() {
        Reference.of(this).release();
    }
}

export function weakRef(target) {
    const type = typeOf(target);

    function check(value) {
        if (!(value instanceof PolyGlueWeakRef)) {
            throw new TypeError("Expected a PolyGlueWeakRef");
        }

        return value;
    }

    return Object.freeze({
        check,
        write: (writer, value) => writer.bytes(Reference.of(check(value)).token),
        read: (reader) => adopt(Object.create(PolyGlueWeakRef.prototype), reader.retain("weak", reader.token()), type),
    });
}
