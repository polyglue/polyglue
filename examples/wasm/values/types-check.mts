import { Header, Packet } from "./bundle/polyglue-wasm.mjs";
import type { Store } from "./bundle/polyglue-wasm.mjs";

export function roundTrip(store: Store): Packet {
    const bytes: Uint8Array = store.binary(new Uint8Array([1, 2]));
    const text: string = store.text("Ada");
    const packet = new Packet(bytes, new Header(text, true));
    // @ts-expect-error Text and binary values have different public types.
    store.binary(text);
    // @ts-expect-error A binary field is exposed through a read-only property.
    packet.payload = bytes;
    return store.echo(packet);
}
