import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";

// The statuses that say a call is not over yet, so an implementation cannot end one with them.
const pending = new Set([PolyGlueStatus.DrainPending, PolyGlueStatus.NotReady]);

// What a thrown value says about itself. App code may throw anything, even a value whose getters or text conversion throw, and reading it must never replace the failure it describes.
export function failureMessage(error) {
    try {
        return String(error?.message ?? error);
    } catch {
        return "The thrown value has no readable message";
    }
}

function isAbort(error) {
    try {
        return error?.name === "AbortError";
    } catch {
        return false;
    }
}

// The failure that native code gets for a value that JavaScript code threw: its own status when it is a PolyGlueError, a cancellation for an abort, and a failed implementation otherwise.
export function providerFailure(error) {
    if (error instanceof PolyGlueError && !pending.has(error.status)) {
        return error.details === null ? new PolyGlueError(error.status, { operation: "", phase: "provider", message: error.message }) : error;
    }

    return new PolyGlueError(isAbort(error) ? PolyGlueStatus.Cancelled : PolyGlueStatus.ProviderFailed, { operation: "", phase: "provider", message: failureMessage(error) });
}

// Runs an adapter of the app, whose own failures become a failed conversion.
export function convert(adapter, value) {
    try {
        return adapter(value);
    } catch (error) {
        if (error instanceof PolyGlueError) {
            throw error;
        }

        throw new PolyGlueError(PolyGlueStatus.ConversionFailed, { operation: "", phase: "conversion", message: failureMessage(error) });
    }
}
