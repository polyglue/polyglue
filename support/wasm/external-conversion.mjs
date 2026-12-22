import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";

// Runs an app adapter that converts an external type. A PolyGlueError passes through, and any other failure becomes a PolyGlueError with the ConversionFailed status that keeps the failure's message.
export function convertExternal(convert) {
    try {
        return convert();
    } catch (error) {
        if (error instanceof PolyGlueError) {
            throw error;
        }

        throw new PolyGlueError(PolyGlueStatus.ConversionFailed, { operation: "", phase: "conversion", message: String(error?.message ?? error) });
    }
}
