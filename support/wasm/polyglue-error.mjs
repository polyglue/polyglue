import { PolyGlueStatus, codeOf } from "./polyglue-status.mjs";

// Every module of an app has its own support copy, so the first one defines the class for all of them, and an error of any module is an instance of it.
const classKey = globalThis.Symbol.for("polyglue.error-class");

globalThis[classKey] ??= class PolyGlueError extends Error {
    // The details are the operation, phase and safe message the failing side published, or null when it published none.
    constructor(status, details = null) {
        if (status === PolyGlueStatus.Ok || codeOf(status) < 0) {
            throw new TypeError(`Unknown PolyGlue failure status ${String(status)}`);
        }

        super(details?.message || `PolyGlue status ${status}`);
        this.name = "PolyGlueError";
        this.status = status;
        this.details = details;
    }
};

export const PolyGlueError = globalThis[classKey];
