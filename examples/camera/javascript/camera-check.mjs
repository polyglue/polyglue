function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function same(actual, expected) {
    return actual.length === expected.length && actual.every((value, index) => value === expected[index]);
}

function status(action) {
    try {
        action();
        return null;
    } catch (error) {
        return error.status ?? String(error);
    }
}

function fixture(api, layout) {
    const channels = layout.format === api.PixelFormat.Rgb8 ? 3 : 4;
    const size = layout.stride * (layout.height - 1) + layout.width * channels;
    return Uint8Array.from({ length: size }, (_, index) => (index * 37 + 11) & 0xff);
}

// An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
function reference(api, layout, pixels) {
    const output = Uint8Array.from(pixels);
    const channels = layout.format === api.PixelFormat.Rgb8 ? 3 : 4;
    const bgra = layout.format === api.PixelFormat.Bgra8;

    for (let row = 0; row < layout.height; row += 1) {
        for (let column = 0; column < layout.width; column += 1) {
            const offset = row * layout.stride + column * channels;
            const red = output[offset + (bgra ? 2 : 0)];
            const green = output[offset + 1];
            const blue = output[offset + (bgra ? 0 : 2)];
            const gray = (77 * red + 150 * green + 29 * blue + 128) >> 8;
            output.fill(gray, offset, offset + 3);
        }
    }

    return output;
}

function verifyFixture(api, processor, layout) {
    const copies = () => api.PolyGlueData.copyCount().copies;
    const pixels = fixture(api, layout);
    const expected = reference(api, layout, pixels);

    const inPlace = api.PolyGlueData.copyOf(pixels);
    const before = copies();
    processor.processInPlace(layout, inPlace);
    check(copies() === before && same(inPlace.toBytes(), expected), "in place without a copy");

    const source = api.PolyGlueData.copyOf(pixels);
    const viewed = copies();
    const converted = processor.process(layout, source);
    check(copies() === viewed + 1 && same(converted.toBytes(), expected), "one copy from a view");
    check(same(source.toBytes(), pixels), "a read view leaves the source unchanged");

    const frame = new api.CameraFrame(layout, new Date(1_700_000_000_000), api.PolyGlueData.copyOf(pixels));
    const framed = copies();
    const gray = processor.grayscale(frame);
    check(copies() === framed + 1 && same(gray.data.toBytes(), expected) && gray.capturedAt.getTime() === frame.capturedAt.getTime(), "one copy for a frame");
}

// JavaScript lends native DataRef storage to the C++ grayscale as a read view, a write view and a frame field. A Uint8Array enters and leaves only through an explicit copy, so every PolyGlue copy is counted.
export async function verifyInterop(api) {
    const processor = api.ImageProcessor.create();
    verifyFixture(api, processor, new api.FrameLayout(4, 3, 12, api.PixelFormat.Rgb8));
    verifyFixture(api, processor, new api.FrameLayout(5, 3, 17, api.PixelFormat.Rgb8));
    verifyFixture(api, processor, new api.FrameLayout(2, 2, 12, api.PixelFormat.Rgba8));
    verifyFixture(api, processor, new api.FrameLayout(3, 3, 13, api.PixelFormat.Bgra8));

    // A frame that does not fit its layout is rejected before C++ writes a single byte.
    for (const layout of [new api.FrameLayout(2, 2, 5, api.PixelFormat.Rgb8), new api.FrameLayout(2, 2, 8, api.PixelFormat.Rgba8), new api.FrameLayout(0, 1, 3, api.PixelFormat.Rgb8)]) {
        const owner = api.PolyGlueData.allocate(12);
        check(status(() => processor.processInPlace(layout, owner)) === api.PolyGlueStatus.InvalidArgument, "an invalid frame is rejected");
        check(owner.toBytes().every((value) => value === 0), "an invalid frame is never written");
    }

    // Storage accepts a write only while one reference owns it, and release() ends the sharing of a slice at once.
    const layout = new api.FrameLayout(4, 3, 12, api.PixelFormat.Rgb8);
    const owner = api.PolyGlueData.copyOf(fixture(api, layout));
    const slice = owner.slice(0, 4);
    check(status(() => processor.processInPlace(layout, owner)) === api.PolyGlueStatus.InvalidState, "a live slice shares the storage");
    slice.release();
    slice.release();
    check(status(() => processor.processInPlace(layout, owner)) === null, "release() ends the sharing at once");
    check(status(() => slice.toBytes()) === api.PolyGlueStatus.StaleHandle, "a released reference is stale");
    api.PolyGlue.release(processor);
}
