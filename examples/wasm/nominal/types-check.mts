import { Access, Envelope, Mode, Settings } from "./bundle/polyglue-wasm.mjs";
import type { Configuration } from "./bundle/polyglue-wasm.mjs";

export function configure(api: Configuration): Envelope {
    const flags: Access = Access.combine(Access.Read, Access.Remote);
    const mode: Mode = api.select(Mode.Default, flags);
    // @ts-expect-error The numeric mask must be validated before it is used as an Access value.
    api.select(mode, 1);
    // @ts-expect-error The mask is a separate public type from the enum.
    api.select(flags, flags);
    return api.configure(new Envelope(new Settings(mode, flags)));
}
