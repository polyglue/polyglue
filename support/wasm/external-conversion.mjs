import { failureMessage } from "./failure-message.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";

// Every module of an app has its own support copy, and a value of one module may hold a record of another, so the state of the adoption pass lives on the global object.
const adoptionKey = Symbol.for("polyglue.adoption");
globalThis[adoptionKey] ??= { active: false, adapted: false };
const adoption = globalThis[adoptionKey];

// Reads a value once without its adapters, so the bridge adopts every owner in it before app code runs. Returns the value and whether it holds an external type, whose representation is then still in its place.
export function readUnadapted(read) {
    adoption.active = true;
    adoption.adapted = false;

    try {
        const value = read();
        return { value, adapted: adoption.adapted };
    } finally {
        adoption.active = false;
    }
}

// Runs an app adapter that converts an external type. A PolyGlueError passes through, and any other failure becomes a PolyGlueError with the ConversionFailed status that keeps the failure's message.
export function convertExternal(convert) {
    try {
        return convert();
    } catch (error) {
        if (error instanceof PolyGlueError) {
            throw error;
        }

        throw new PolyGlueError(PolyGlueStatus.ConversionFailed, { operation: "", phase: "conversion", message: failureMessage(error) });
    }
}

// Converts a representation that native code handed over into the app's own type. The adoption pass keeps the representation.
export function adaptExternal(representation, convert) {
    if (adoption.active) {
        adoption.adapted = true;
        return representation;
    }

    return convertExternal(() => convert(representation));
}
