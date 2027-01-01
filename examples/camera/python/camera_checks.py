import datetime
import gc
import time
from collections.abc import Callable

from camera.camera_frame import CameraFrame
from camera.frame_layout import FrameLayout
from camera.image_processor import ImageProcessor
from camera.pixel_format import PixelFormat
from polyglue_support.data import PolyGlueData
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# Python lends native DataRef storage to the C++ grayscale as a read view, a write view and a frame field. Bytes enter and leave only through an explicit copy, so every PolyGlue copy is counted.
class CameraChecks:
    @staticmethod
    def run() -> None:
        processor = ImageProcessor.create()
        CameraChecks.fixture_converts(processor, FrameLayout(width=4, height=3, stride=12, format=PixelFormat.RGB_8))
        CameraChecks.fixture_converts(processor, FrameLayout(width=5, height=3, stride=17, format=PixelFormat.RGB_8))
        CameraChecks.fixture_converts(processor, FrameLayout(width=2, height=2, stride=12, format=PixelFormat.RGBA_8))
        CameraChecks.fixture_converts(processor, FrameLayout(width=3, height=3, stride=13, format=PixelFormat.BGRA_8))
        CameraChecks.invalid_frames_are_rejected(processor)
        CameraChecks.release_ends_sharing(processor)
        print("Python camera passed")

    @staticmethod
    def fixture_converts(processor: ImageProcessor, layout: FrameLayout) -> None:
        pixels = CameraChecks.fixture(layout)
        expected = CameraChecks.reference(layout, pixels)

        in_place = PolyGlueData.copy(pixels)
        before = CameraChecks.copies()
        processor.process_in_place(layout, in_place)
        CameraChecks.require(CameraChecks.copies() == before and in_place.to_bytes() == expected, "in place without a copy")

        source = PolyGlueData.copy(pixels)
        viewed = CameraChecks.copies()
        converted = processor.process(layout, source)
        CameraChecks.require(CameraChecks.copies() == viewed + 1 and converted.to_bytes() == expected, "one copy from a view")
        CameraChecks.require(source.to_bytes() == pixels, "a read view leaves the source unchanged")

        frame = CameraFrame(layout=layout, captured_at=datetime.datetime.fromtimestamp(1_700_000_000, datetime.UTC), data=PolyGlueData.copy(pixels))
        framed = CameraChecks.copies()
        gray = processor.grayscale(frame)
        CameraChecks.require(CameraChecks.copies() == framed + 1 and gray.data.to_bytes() == expected and gray.captured_at == frame.captured_at, "one copy for a frame")

    # A frame that does not fit its layout is rejected before C++ writes a single byte.
    @staticmethod
    def invalid_frames_are_rejected(processor: ImageProcessor) -> None:
        layouts = [FrameLayout(width=2, height=2, stride=5, format=PixelFormat.RGB_8), FrameLayout(width=2, height=2, stride=8, format=PixelFormat.RGBA_8), FrameLayout(width=0, height=1, stride=3, format=PixelFormat.RGB_8)]

        for layout in layouts:
            owner = PolyGlueData.allocate(12)
            CameraChecks.require(CameraChecks.status(processor.process_in_place, layout, owner) is PolyGlueStatus.INVALID_ARGUMENT, "an invalid frame is rejected")
            CameraChecks.require(owner.to_bytes() == bytes(12), "an invalid frame is never written")

    # Storage accepts a write only while one reference owns it. A slice the check drops keeps the storage shared until the collector releases the slice, and release() ends the sharing at once.
    @staticmethod
    def release_ends_sharing(processor: ImageProcessor) -> None:
        layout = FrameLayout(width=4, height=3, stride=12, format=PixelFormat.RGB_8)
        owner = PolyGlueData.copy(CameraChecks.fixture(layout))
        CameraChecks.require(owner.slice(0, 4).size == 4, "a slice keeps its length")
        deadline = time.monotonic() + 10

        while CameraChecks.status(processor.process_in_place, layout, owner) is not None:
            CameraChecks.require(time.monotonic() < deadline, "Collecting a dropped slice releases its storage reference")
            gc.collect()

        piece = owner.slice(0, 4)
        CameraChecks.require(CameraChecks.status(processor.process_in_place, layout, owner) is PolyGlueStatus.INVALID_STATE, "a live slice shares the storage")
        piece.release()
        piece.release()
        CameraChecks.require(CameraChecks.status(processor.process_in_place, layout, owner) is None, "release() ends the sharing at once")
        CameraChecks.require(CameraChecks.status(piece.to_bytes) is PolyGlueStatus.STALE_HANDLE, "a released reference is stale")

    @staticmethod
    def status(action: Callable[..., object], *arguments: object) -> PolyGlueStatus | None:
        try:
            action(*arguments)
        except PolyGlueError as error:
            return error.status

        return None

    @staticmethod
    def copies() -> int:
        return PolyGlueData.copy_count()[0]

    @staticmethod
    def require(condition: bool, message: str) -> None:
        if not condition:
            raise AssertionError(message)

    @staticmethod
    def fixture(layout: FrameLayout) -> bytes:
        channels = 3 if layout.format is PixelFormat.RGB_8 else 4
        size = layout.stride * (layout.height - 1) + layout.width * channels
        return bytes((index * 37 + 11) & 0xFF for index in range(size))

    # An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
    @staticmethod
    def reference(layout: FrameLayout, pixels: bytes) -> bytes:
        output = bytearray(pixels)
        channels = 3 if layout.format is PixelFormat.RGB_8 else 4
        bgra = layout.format is PixelFormat.BGRA_8

        for row in range(layout.height):
            for column in range(layout.width):
                offset = row * layout.stride + column * channels
                red = output[offset + (2 if bgra else 0)]
                green = output[offset + 1]
                blue = output[offset + (0 if bgra else 2)]
                gray = (77 * red + 150 * green + 29 * blue + 128) >> 8
                output[offset : offset + 3] = bytes((gray, gray, gray))

        return bytes(output)
