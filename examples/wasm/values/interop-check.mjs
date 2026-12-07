function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function rejects(expected, action) {
    try {
        action();
    } catch (error) {
        check(error.status === expected, `Expected status ${expected}, received ${error}`);
        return;
    }

    throw new Error(`Expected status ${expected}`);
}

export async function verifyInterop(api) {
    const services = api.ServiceRegistry;
    api.StoreFixture.setService();
    const native = services.get(api.Store);
    const text = "\uFEFF\uFEFFe\u0301\0\u{1f4a1}";
    const bytes = new Uint8Array([0xff, 0, 0x80]);

    try {
        const letter = new api.Letter(bytes, new api.Envelope(text, true));
        bytes[0] = 0;
        letter.payload[0] = 0;
        const returned = native.echo(letter);
        check(returned.envelope.text === text && returned.envelope.active, "Nested UTF-8 text round trips exactly");
        check(returned.payload.join(",") === "255,0,128", "Records snapshotted caller-owned bytes");
        check(native.text(text) === text && native.length(text) === 14n, "UTF-8 byte length preserves BOM, NUL and supplementary characters");
        check(native.text("") === "" && native.binary(new Uint8Array()).length === 0, "Empty values remain present");
        const direct = native.binary(letter.payload);
        direct[0] = 0;
        check(letter.payload[0] === 255 && returned.payload[0] === 255, "Binary results are independent");

        rejects("invalidArgument", () => native.text("\ud800"));
        rejects("invalidArgument", () => native.binary(new Int8Array(1)));
        const detached = new Uint8Array(1);
        structuredClone(detached.buffer, { transfer: [detached.buffer] });
        rejects("invalidArgument", () => native.binary(detached));
        const resizable = new ArrayBuffer(4, { maxByteLength: 8 });
        const view = new Uint8Array(resizable, 2, 2);
        resizable.resize(1);
        rejects("invalidArgument", () => native.binary(view));
        if (typeof SharedArrayBuffer !== "undefined") {
            rejects("invalidArgument", () => native.binary(new Uint8Array(new SharedArrayBuffer(1))));
        }
        rejects("invalidDescriptor", () => native.text("bad result"));

        services.set(api.Store, {
            echo: (input) => new api.Letter(input.payload, new api.Envelope(input.envelope.text, input.envelope.active)),
            text(input) {
                if (input === "provider error") {
                    throw new api.PolyGlueError(api.PolyGlueStatus.ProviderFailed);
                }

                return input === "invalid JS result" ? "\ud800" : input;
            },
            binary: (input) => input,
            length: (input) => BigInt(new TextEncoder().encode(input).length),
        });

        api.StoreFixture.verify();
        const managed = services.get(api.Store);
        rejects("invalidDescriptor", () => managed.text("invalid JS result"));
    } finally {
        services.clear(api.Store);
    }
}
