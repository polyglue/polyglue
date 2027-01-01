import { PolyGlueStatus, codeOf } from "./polyglue-status.mjs";

export class PolyGlueError extends Error {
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
}
