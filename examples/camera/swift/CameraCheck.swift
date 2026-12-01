import CameraBindings
import Foundation

struct Fixture {
    let name: String
    let layout: FrameLayout
    let pixels: Data
}

@main
struct CameraCheck {
    // Swift passes its own Data to the C++ grayscale as a borrowed view without copying, writes in place through a mutable view, and shares a DataRef inside a frame record.
    static func main() throws {
        let processor = try ImageProcessor.create()
        let fixtures = [
            fixture("RGB8 tight 4x3", width: 4, height: 3, stride: 12, format: .rgb8),
            fixture("RGB8 odd 5x3 with padded stride", width: 5, height: 3, stride: 17, format: .rgb8),
            fixture("RGBA8 2x2 with padded stride", width: 2, height: 2, stride: 12, format: .rgba8),
            fixture("BGRA8 odd 3x3 with padded stride", width: 3, height: 3, stride: 13, format: .bgra8),
        ]

        for fixture in fixtures {
            try checkFixture(processor, fixture)
        }

        try checkInvalid(processor)
        print("Swift camera passed")
    }

    static func checkFixture(_ processor: ImageProcessor, _ fixture: Fixture) throws {
        let expected = reference(fixture)

        var inPlace = fixture.pixels
        let beforeInPlace = PolyGlueData.copyCount()
        try processor.processInPlace(layout: fixture.layout, data: &inPlace)
        precondition(inPlace == expected && PolyGlueData.copyCount().copies == beforeInPlace.copies, "\(fixture.name): in place without a copy")

        let beforeView = PolyGlueData.copyCount()
        let viewed = try processor.process(layout: fixture.layout, data: fixture.pixels)
        let viewCopies = PolyGlueData.copyCount().copies
        let viewedBytes = try viewed.bytes()
        precondition(viewedBytes == expected && viewCopies == beforeView.copies + 1, "\(fixture.name): one copy from a view")

        let source = try PolyGlueData.copy(fixture.pixels)
        let frame = CameraFrame(layout: fixture.layout, capturedAt: PolyGlueTimestamp(microseconds: 1_700_000_000_000_000), data: source)
        let beforeFrame = PolyGlueData.copyCount()
        let converted = try processor.grayscale(frame: frame)
        let frameCopies = PolyGlueData.copyCount().copies
        let convertedBytes = try converted.data.bytes()
        let sourceBytes = try source.bytes()
        precondition(convertedBytes == expected && frameCopies == beforeFrame.copies + 1, "\(fixture.name): one copy for a frame")
        precondition(sourceBytes == fixture.pixels && converted.capturedAt.microseconds == frame.capturedAt.microseconds, "\(fixture.name): the source frame is unchanged")
    }

    // A frame that does not fit its layout is rejected before C++ writes a single byte.
    static func checkInvalid(_ processor: ImageProcessor) throws {
        let layouts = [
            FrameLayout(width: 2, height: 2, stride: 5, format: .rgb8),
            FrameLayout(width: 2, height: 2, stride: 8, format: .rgba8),
            FrameLayout(width: 0, height: 1, stride: 3, format: .rgb8),
        ]

        for layout in layouts {
            var pixels = Data(count: 12)

            do {
                try processor.processInPlace(layout: layout, data: &pixels)
                preconditionFailure("an invalid frame was accepted")
            } catch let error as PolyGlueRuntimeError {
                precondition(error.status == .invalidArgument && pixels == Data(count: 12))
            }
        }
    }

    static func fixture(_ name: String, width: Int32, height: Int32, stride: Int32, format: PixelFormat) -> Fixture {
        let channels = format == .rgb8 ? 3 : 4
        let size = Int(stride) * Int(height - 1) + Int(width) * channels
        var pixels = Data(count: size)

        for index in 0..<size {
            pixels[index] = UInt8(truncatingIfNeeded: index * 37 + 11)
        }

        return Fixture(name: name, layout: FrameLayout(width: width, height: height, stride: stride, format: format), pixels: pixels)
    }

    // An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
    static func reference(_ fixture: Fixture) -> Data {
        var output = fixture.pixels
        let channels = fixture.layout.format == .rgb8 ? 3 : 4
        let bgra = fixture.layout.format == .bgra8

        for row in 0..<Int(fixture.layout.height) {
            for column in 0..<Int(fixture.layout.width) {
                let offset = row * Int(fixture.layout.stride) + column * channels
                let red = Int(output[offset + (bgra ? 2 : 0)])
                let green = Int(output[offset + 1])
                let blue = Int(output[offset + (bgra ? 0 : 2)])
                let gray = UInt8((77 * red + 150 * green + 29 * blue + 128) >> 8)
                output[offset] = gray
                output[offset + 1] = gray
                output[offset + 2] = gray
            }
        }

        return output
    }
}
