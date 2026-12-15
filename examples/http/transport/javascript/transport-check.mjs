import { FetchTransport } from "./fetch-transport.mjs";

// C++ drives the fixture cases through the JavaScript transport in the service slot. Each fetch settles on this event loop, which the C++ check never blocks.
export async function verifyInterop(api, wasm, createModule, [port]) {
    if (port === undefined) {
        throw new Error("usage: node-check.mjs <bundle> <wasm> transport-check.mjs <fixture port>");
    }

    api.ServiceRegistry.set(api.HttpTransport, new FetchTransport(api));
    const cases = await api.TransportFixture.verify(Number.parseInt(port, 10));
    api.ServiceRegistry.clear(api.HttpTransport);
    console.log(`JavaScript HTTP transport passed: ${cases}`);
}
