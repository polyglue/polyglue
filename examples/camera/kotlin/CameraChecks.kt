package polyglue.example

import polyglue.support.PolyGlueData
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import sample.camera.CameraFrame
import sample.camera.FrameLayout
import sample.camera.ImageProcessor
import sample.camera.PixelFormat

// Kotlin lends native DataRef storage to the C++ grayscale as a read view, a write view and a frame field. A ByteArray enters and leaves only through an explicit copy, so every PolyGlue copy is counted.
object CameraChecks {
    fun verify() {
        ImageProcessor.create().use { processor ->
            verifyFixture(processor, FrameLayout(4, 3, 12, PixelFormat.Rgb8))
            verifyFixture(processor, FrameLayout(5, 3, 17, PixelFormat.Rgb8))
            verifyFixture(processor, FrameLayout(2, 2, 12, PixelFormat.Rgba8))
            verifyFixture(processor, FrameLayout(3, 3, 13, PixelFormat.Bgra8))
            verifyInvalid(processor)
        }

        println("Kotlin camera passed")
    }

    private fun verifyFixture(processor: ImageProcessor, layout: FrameLayout) {
        val pixels = fixture(layout)
        val expected = reference(layout, pixels)

        PolyGlueData.copyOf(pixels).use { owner ->
            val before = copies()
            processor.processInPlace(layout, owner)
            check(copies() == before && owner.toByteArray().contentEquals(expected)) { "in place without a copy" }
        }

        PolyGlueData.copyOf(pixels).use { owner ->
            val before = copies()

            processor.process(layout, owner).use { converted ->
                check(copies() == before + 1 && converted.toByteArray().contentEquals(expected)) { "one copy from a view" }
            }

            check(owner.toByteArray().contentEquals(pixels)) { "a read view leaves the source unchanged" }
        }

        PolyGlueData.copyOf(pixels).use { owner ->
            val frame = CameraFrame(layout, java.time.Instant.ofEpochSecond(1_700_000_000), owner)
            val before = copies()
            val converted = processor.grayscale(frame)

            converted.data.use { result ->
                check(copies() == before + 1 && result.toByteArray().contentEquals(expected) && converted.capturedAt == frame.capturedAt) { "one copy for a frame" }
            }
        }
    }

    // A frame that does not fit its layout is rejected before C++ writes a single byte.
    private fun verifyInvalid(processor: ImageProcessor) {
        val layouts = listOf(FrameLayout(2, 2, 5, PixelFormat.Rgb8), FrameLayout(2, 2, 8, PixelFormat.Rgba8), FrameLayout(0, 1, 3, PixelFormat.Rgb8))

        for (layout in layouts) {
            PolyGlueData.allocate(12).use { owner ->
                val failure = runCatching { processor.processInPlace(layout, owner) }.exceptionOrNull()
                check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.InvalidArgument) { "an invalid frame is rejected" }
                check(owner.toByteArray().all { byte -> byte == 0.toByte() }) { "an invalid frame is never written" }
            }
        }
    }

    private fun copies(): Long = PolyGlueData.copyCount()[0]

    private fun fixture(layout: FrameLayout): ByteArray {
        val channels = if (layout.format == PixelFormat.Rgb8) 3 else 4
        val size = layout.stride * (layout.height - 1) + layout.width * channels
        return ByteArray(size) { index -> (index * 37 + 11).toByte() }
    }

    // An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
    private fun reference(layout: FrameLayout, pixels: ByteArray): ByteArray {
        val output = pixels.copyOf()
        val channels = if (layout.format == PixelFormat.Rgb8) 3 else 4
        val bgra = layout.format == PixelFormat.Bgra8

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
