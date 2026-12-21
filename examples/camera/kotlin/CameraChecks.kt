package polyglue.example

import polyglue.support.PolyGlueData
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import sample.camera.kotlin.CameraFrame
import sample.camera.kotlin.FrameLayout
import sample.camera.kotlin.ImageProcessor
import sample.camera.kotlin.PixelFormat

// Kotlin lends native DataRef storage to the C++ grayscale as a read view, a write view and a frame field. A ByteArray enters and leaves only through an explicit copy, so every PolyGlue copy is counted.
object CameraChecks {
    fun verify() {
        val processor = ImageProcessor.create()
        verifyFixture(processor, FrameLayout(4, 3, 12, PixelFormat.RGB_8))
        verifyFixture(processor, FrameLayout(5, 3, 17, PixelFormat.RGB_8))
        verifyFixture(processor, FrameLayout(2, 2, 12, PixelFormat.RGBA_8))
        verifyFixture(processor, FrameLayout(3, 3, 13, PixelFormat.BGRA_8))
        verifyInvalid(processor)
        verifyRelease(processor)

        println("Kotlin camera passed")
    }

    private fun verifyFixture(processor: ImageProcessor, layout: FrameLayout) {
        val pixels = fixture(layout)
        val expected = reference(layout, pixels)

        val inPlace = PolyGlueData.copyOf(pixels)
        val before = copies()
        processor.processInPlace(layout, inPlace)
        check(copies() == before && inPlace.toByteArray().contentEquals(expected)) { "in place without a copy" }

        val source = PolyGlueData.copyOf(pixels)
        val viewed = copies()
        val converted = processor.process(layout, source)
        check(copies() == viewed + 1 && converted.toByteArray().contentEquals(expected)) { "one copy from a view" }
        check(source.toByteArray().contentEquals(pixels)) { "a read view leaves the source unchanged" }

        val frame = CameraFrame(layout, java.time.Instant.ofEpochSecond(1_700_000_000), PolyGlueData.copyOf(pixels))
        val framed = copies()
        val gray = processor.grayscale(frame)
        check(copies() == framed + 1 && gray.data.toByteArray().contentEquals(expected) && gray.capturedAt == frame.capturedAt) { "one copy for a frame" }
    }

    // A frame that does not fit its layout is rejected before C++ writes a single byte.
    private fun verifyInvalid(processor: ImageProcessor) {
        val layouts = listOf(FrameLayout(2, 2, 5, PixelFormat.RGB_8), FrameLayout(2, 2, 8, PixelFormat.RGBA_8), FrameLayout(0, 1, 3, PixelFormat.RGB_8))

        for (layout in layouts) {
            val owner = PolyGlueData.allocate(12)
            check(status { processor.processInPlace(layout, owner) } == PolyGlueStatus.InvalidArgument) { "an invalid frame is rejected" }
            check(owner.toByteArray().all { byte -> byte == 0.toByte() }) { "an invalid frame is never written" }
        }
    }

    // Storage accepts a write only while one reference owns it. A slice the check drops keeps the storage shared until the collector releases the slice, and release() ends the sharing at once.
    private fun verifyRelease(processor: ImageProcessor) {
        val layout = FrameLayout(4, 3, 12, PixelFormat.RGB_8)
        val owner = PolyGlueData.copyOf(fixture(layout))
        dropSlice(owner)
        awaitCollected("Collecting a dropped slice releases its storage reference") { status { processor.processInPlace(layout, owner) } == null }

        val slice = owner.slice(0, 4)
        check(status { processor.processInPlace(layout, owner) } == PolyGlueStatus.InvalidState) { "a live slice shares the storage" }
        slice.release()
        slice.release()
        check(status { processor.processInPlace(layout, owner) } == null) { "release() ends the sharing at once" }
        check(status { slice.toByteArray() } == PolyGlueStatus.StaleHandle) { "a released reference is stale" }
    }

    // The slice is made in its own frame, so nothing on the caller's stack keeps it reachable.
    private fun dropSlice(owner: PolyGlueData) {
        check(owner.slice(0, 4).size == 4L)
    }

    // The collector runs when the runtime decides, so the check asks for it until the condition holds or the time runs out.
    private fun awaitCollected(message: String, condition: () -> Boolean) {
        val deadline = System.nanoTime() + 10_000_000_000L

        while (!condition()) {
            check(System.nanoTime() < deadline) { message }
            Runtime.getRuntime().gc()
            Thread.sleep(10)
        }
    }

    private fun status(action: () -> Unit): PolyGlueStatus? = try {
        action()
        null
    } catch (error: PolyGlueRuntimeError) {
        error.status
    }

    private fun copies(): Long = PolyGlueData.copyCount()[0]

    private fun fixture(layout: FrameLayout): ByteArray {
        val channels = if (layout.format == PixelFormat.RGB_8) 3 else 4
        val size = layout.stride * (layout.height - 1) + layout.width * channels
        return ByteArray(size) { index -> (index * 37 + 11).toByte() }
    }

    // An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
    private fun reference(layout: FrameLayout, pixels: ByteArray): ByteArray {
        val output = pixels.copyOf()
        val channels = if (layout.format == PixelFormat.RGB_8) 3 else 4
        val bgra = layout.format == PixelFormat.BGRA_8

        for (row in 0 until layout.height) {
            for (column in 0 until layout.width) {
                val offset = row * layout.stride + column * channels
                val red = output[offset + if (bgra) 2 else 0].toInt() and 0xff
                val green = output[offset + 1].toInt() and 0xff
                val blue = output[offset + if (bgra) 0 else 2].toInt() and 0xff
                val gray = ((77 * red + 150 * green + 29 * blue + 128) shr 8).toByte()
                output[offset] = gray
                output[offset + 1] = gray
                output[offset + 2] = gray
            }
        }

        return output
    }
}
