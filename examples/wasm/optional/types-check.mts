import { Selection } from "./bundle/polyglue-wasm.mjs";
import type { Preferences } from "./bundle/polyglue-wasm.mjs";

export function select(preferences: Preferences): Selection | null {
    const fields = new Selection("", { enabled: false, attachment: new Uint8Array() });
    const missing = new Selection("");
    const enabled: boolean | null = missing.enabled;
    preferences.lookup(null);
    preferences.limit(enabled ? 0 : null);
    // @ts-expect-error A call requires an explicit nullable argument.
    preferences.lookup();
    // @ts-expect-error The IDL defines null as an absent value.
    preferences.limit(undefined);
    // @ts-expect-error An omitted field may not be explicitly undefined.
    new Selection("", { enabled: undefined });
    // @ts-expect-error An omitted options object may not be explicitly undefined.
    new Selection("", undefined);
    // @ts-expect-error A constructed field is read-only.
    fields.attachment = null;
    return preferences.select(fields);
}
