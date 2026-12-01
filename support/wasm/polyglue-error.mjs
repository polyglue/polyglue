import { PolyGlueStatus, codeOf } from "./polyglue-status.mjs";

export class PolyGlueError extends Error {
    constructor(status) {
        if (status === PolyGlueStatus.Ok || codeOf(status) < 0) {
            throw new TypeError(`Unknown PolyGlue failure status ${String(status)}`);
        }

        super(`PolyGlue status ${status}`);
        this.name = "PolyGlueError";
        this.status = status;
    }
}
