const statuses = Object.freeze(["ok", "invalidArgument", "invalidDescriptor", "invalidOrigin", "staleHandle", "wrongHandleKind", "incompatibleContract", "incompatibleAbi", "closedContext", "invalidState", "resourceExhausted", "drainPending", "internalError", "providerFailed", "cancelled", "hostLost", "notReady", "schedulerRejected", "closedAttachment", "missingService", "missingStaticBinding", "duplicateStaticBinding", "unsupportedCapability", "unavailablePlatform", "wrongExecutor", "unsupportedSync", "reentrantWait", "conversionFailed", "precisionLoss", "deadlineExceeded"]);

// A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
export function statusOf(code) {
    return statuses[code] ?? "internalError";
}

export function codeOf(status) {
    return statuses.indexOf(status);
}

export class PolyGlueError extends Error {
    constructor(status) {
        if (status === "ok" || !statuses.includes(status)) {
            throw new TypeError(`Unknown PolyGlue failure status ${String(status)}`);
        }

        super(`PolyGlue status ${status}`);
        this.name = "PolyGlueError";
        this.status = status;
    }
}
