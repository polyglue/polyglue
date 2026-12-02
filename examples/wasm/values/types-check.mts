import { Envelope, Letter } from "./bundle/messages.mjs";
import type { Store } from "./bundle/messages.mjs";

export function roundTrip(store: Store): Letter {
    const bytes: Uint8Array = store.binary(new Uint8Array([1, 2]));
    const text: string = store.text("Ada");
    const letter = new Letter(bytes, new Envelope(text, true));
    // @ts-expect-error Text and binary values have different public types.
    store.binary(text);
    // @ts-expect-error A binary field is exposed through a read-only property.
    letter.payload = bytes;
    return store.echo(letter);
}
