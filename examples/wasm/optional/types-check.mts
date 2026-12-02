import { Selection } from "./bundle/web-preferences.mjs";
import type { Preferences } from "./bundle/web-preferences.mjs";

export function select(preferences: Preferences): Selection | null {
    const fields = new Selection("", { enabled: false, attachment: new Uint8Array() });
    const missing = new Selection("");
    const enabled: boolean | null = missing.enabled;
    const accountId: bigint = missing.accountId;
    const maxima: BigUint64Array = missing.maxima;
    const samples: Float32Array | null = missing.samples;
    preferences.wide(maxima);
    const digits: ReadonlyArray<bigint> = preferences.sequence([maxima[0]]);
    new Selection("", { digits, decisions: [true], rates: [0.1] });
    const names: ReadonlyArray<string> = preferences.texts(["hello", ""]);
    const blobs: ReadonlyArray<Uint8Array> = preferences.binary([new Uint8Array([0, 255])]);
    new Selection("", { names, blobs });
    // @ts-expect-error Binary list elements are typed byte arrays.
    preferences.binary([[0, 255]]);
    // @ts-expect-error A typed array has a different public contract from a list.
    preferences.sequence(maxima);
    // @ts-expect-error A list requires the canonical scalar type.
    preferences.sequence([42]);
    new Selection("", { samples, switches: new Uint8Array([1, 0]) });
    // @ts-expect-error The array element width must be exact.
    preferences.wide(new Uint32Array(2));
    // @ts-expect-error Float64Array has a different binary representation.
    new Selection("", { samples: new Float64Array(1) });
    new Selection("", { biography: null, accountId });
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
    // @ts-expect-error A non-nullable field cannot take null even with a default.
    new Selection("", { accountId: null });
    // @ts-expect-error A non-nullable field cannot take an explicit undefined.
    new Selection("", { accountId: undefined });
    // @ts-expect-error A required field without a default must be passed.
    new Selection();
    // @ts-expect-error A constructed field is read-only.
    fields.attachment = null;
    return preferences.select(fields);
}
