package polyglue.example;

import java.time.Instant;
import java.util.Arrays;
import java.util.List;
import java.util.function.BooleanSupplier;
import polyglue.support.PolyGlueData;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import sample.camera.CameraFrame;
import sample.camera.FrameLayout;
import sample.camera.ImageProcessor;
import sample.camera.PixelFormat;

// Java lends native DataRef storage to the C++ grayscale as a read view, a write view and a frame field. A byte array enters and leaves only through an explicit copy, so every PolyGlue copy is counted.
public final class CameraChecks {
    private CameraChecks() {}

    public static void verify() throws InterruptedException {
        ImageProcessor processor = ImageProcessor.create();
        verifyFixture(processor, new FrameLayout(4, 3, 12, PixelFormat.RGB_8));
        verifyFixture(processor, new FrameLayout(5, 3, 17, PixelFormat.RGB_8));
        verifyFixture(processor, new FrameLayout(2, 2, 12, PixelFormat.RGBA_8));
        verifyFixture(processor, new FrameLayout(3, 3, 13, PixelFormat.BGRA_8));
        verifyInvalid(processor);
        verifyRelease(processor);

        System.out.println("Java camera passed");
    }

    private static void verifyFixture(ImageProcessor processor, FrameLayout layout) {
        byte[] pixels = fixture(layout);
        byte[] expected = reference(layout, pixels);

        PolyGlueData inPlace = PolyGlueData.copyOf(pixels);
        long before = copies();
        processor.processInPlace(layout, inPlace);
        check(copies() == before && Arrays.equals(inPlace.toByteArray(), expected), "in place without a copy");

        PolyGlueData source = PolyGlueData.copyOf(pixels);
        long viewed = copies();
        PolyGlueData converted = processor.process(layout, source);
        check(copies() == viewed + 1 && Arrays.equals(converted.toByteArray(), expected), "one copy from a view");
        check(Arrays.equals(source.toByteArray(), pixels), "a read view leaves the source unchanged");

        CameraFrame frame = new CameraFrame(layout, Instant.ofEpochSecond(1_700_000_000L), PolyGlueData.copyOf(pixels));
        long framed = copies();
        CameraFrame gray = processor.grayscale(frame);
        check(copies() == framed + 1 && Arrays.equals(gray.data().toByteArray(), expected) && gray.capturedAt().equals(frame.capturedAt()), "one copy for a frame");
    }

    // A frame that does not fit its layout is rejected before C++ writes a single byte.
    private static void verifyInvalid(ImageProcessor processor) {
        List<FrameLayout> layouts = List.of(new FrameLayout(2, 2, 5, PixelFormat.RGB_8), new FrameLayout(2, 2, 8, PixelFormat.RGBA_8), new FrameLayout(0, 1, 3, PixelFormat.RGB_8));

        for (FrameLayout layout : layouts) {
            PolyGlueData owner = PolyGlueData.allocate(12);
            check(status(() -> processor.processInPlace(layout, owner)) == PolyGlueStatus.InvalidArgument, "an invalid frame is rejected");
            check(Arrays.equals(owner.toByteArray(), new byte[12]), "an invalid frame is never written");
        }
    }

    // Storage accepts a write only while one reference owns it. A slice the check drops keeps the storage shared until the collector releases the slice, and release() ends the sharing at once.
    private static void verifyRelease(ImageProcessor processor) throws InterruptedException {
        FrameLayout layout = new FrameLayout(4, 3, 12, PixelFormat.RGB_8);
        PolyGlueData owner = PolyGlueData.copyOf(fixture(layout));
        dropSlice(owner);
        awaitCollected("Collecting a dropped slice releases its storage reference", () -> status(() -> processor.processInPlace(layout, owner)) == null);

        PolyGlueData slice = owner.slice(0, 4);
        check(status(() -> processor.processInPlace(layout, owner)) == PolyGlueStatus.InvalidState, "a live slice shares the storage");
        slice.release();
        slice.release();
        check(status(() -> processor.processInPlace(layout, owner)) == null, "release() ends the sharing at once");
        check(status(slice::toByteArray) == PolyGlueStatus.StaleHandle, "a released reference is stale");
    }

    // The slice is made in its own frame, so nothing on the caller's stack keeps it reachable.
    private static void dropSlice(PolyGlueData owner) {
        check(owner.slice(0, 4).getSize() == 4L, "a slice keeps its length");
    }

    // The collector runs when the runtime decides, so the check asks for it until the condition holds or the time runs out.
    private static void awaitCollected(String message, BooleanSupplier condition) throws InterruptedException {
        long deadline = System.nanoTime() + 10_000_000_000L;

        while (!condition.getAsBoolean()) {
            check(System.nanoTime() < deadline, message);
            System.gc();
            Thread.sleep(10);
        }
    }

    private static PolyGlueStatus status(Runnable action) {
        try {
            action.run();
            return null;
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus();
        }
    }

    private static long copies() {
        return PolyGlueData.copyCount()[0];
    }

    private static byte[] fixture(FrameLayout layout) {
        int channels = layout.format() == PixelFormat.RGB_8 ? 3 : 4;
        int size = layout.stride() * (layout.height() - 1) + layout.width() * channels;
        byte[] pixels = new byte[size];

        for (int index = 0; index < size; index++) {
            pixels[index] = (byte) (index * 37 + 11);
        }

        return pixels;
    }

    // An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
    private static byte[] reference(FrameLayout layout, byte[] pixels) {
        byte[] output = pixels.clone();
        int channels = layout.format() == PixelFormat.RGB_8 ? 3 : 4;
        boolean bgra = layout.format() == PixelFormat.BGRA_8;

        for (int row = 0; row < layout.height(); row++) {
            for (int column = 0; column < layout.width(); column++) {
                int offset = row * layout.stride() + column * channels;
                int red = output[offset + (bgra ? 2 : 0)] & 0xff;
                int green = output[offset + 1] & 0xff;
                int blue = output[offset + (bgra ? 0 : 2)] & 0xff;
                byte gray = (byte) ((77 * red + 150 * green + 29 * blue + 128) >> 8);
                output[offset] = gray;
                output[offset + 1] = gray;
                output[offset + 2] = gray;
            }
        }

        return output;
    }

    private static void check(boolean condition, String message) {
        if (!condition) {
            throw new IllegalStateException(message);
        }
    }
}
