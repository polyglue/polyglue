import { closeHost, openHost } from "./javascript-host.mjs";
import { Reference } from "./reference.mjs";

export { PolyGlueData } from "./polyglue-data.mjs";
export { PolyGlueError } from "./polyglue-error.mjs";
export { DataClass } from "./data-class.mjs";
export { PolyGlueStatus } from "./polyglue-status.mjs";
export { PolyGlueWeakRef } from "./polyglue-weak-ref.mjs";
export { ServiceRegistry } from "./service-registry.mjs";

export const PolyGlue = Object.freeze({ load: openHost, close: closeHost, release: (value) => Reference.of(value)?.release() });
