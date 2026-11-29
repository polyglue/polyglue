export class PolyGlueError extends Error {
    constructor(status) {
        super(`PolyGlue status ${status}`);
        this.name = "PolyGlueError";
        this.status = status;
    }
}
