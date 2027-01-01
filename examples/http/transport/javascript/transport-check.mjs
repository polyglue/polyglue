import { FetchTransport } from "./fetch-transport.mjs";

// C++ drives the fixture cases through the JavaScript transport in the service slot. Each fetch settles on this event loop, which the C++ check never blocks.
export async function verifyInterop(api, wasm, createModule, [port]) {
    if (port === undefined) {
        throw new Error("usage: node-check.mjs <bundle> <wasm> transport-check.mjs <fixture port>");
    }

    const transport = new FetchTransport(api);
    api.ServiceRegistry.set(api.HttpTransport, transport);
    const cases = await api.TransportFixture.verify(Number.parseInt(port, 10));

    // The call copies its arguments before it returns, so a later change of the array never reaches the transport.
    const body = new Uint8Array([1, 2, 3]);
    const echoed = api.ServiceRegistry.get(api.HttpTransport).fetch(new api.HttpRequest(`http://127.0.0.1:${port}/echo`, "POST", []), body);
    body.fill(9);

    if ((await echoed).body.join(",") !== "1,2,3") {
        throw new Error("JavaScript changed the body of a fetch that already started");
    }

    // The C++ transport that takes the slot answers while a JavaScript fetch is in flight, and the fetch still ends with its reply.
    await api.TransportFixture.replaceDuringFetch(Number.parseInt(port, 10));
    const replaced = await api.TransportFixture.fetchText("replacement");
    await transport.fetch(new api.HttpRequest(`http://127.0.0.1:${port}/release`, "GET", []), null);
    const held = await api.TransportFixture.finishFetch();

    if (replaced !== "replacement" || held !== "held") {
        throw new Error(`JavaScript transport replacement failed: ${replaced}, ${held}`);
    }

    console.log(`JavaScript HTTP transport passed: ${cases}`);
}
