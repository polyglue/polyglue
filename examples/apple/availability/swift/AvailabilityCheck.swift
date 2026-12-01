import AvailabilityBindings
import Synchronization

// Counts every call that reaches Swift, so the check can prove the unavailable method never ran.
final class SwiftCamera: Camera, Sendable {
    let captured = Atomic<Int>(0)

    @available(iOS 99.0, macOS 99.0, *)
    func capture(frame: Frame) throws -> Frame {
        captured.add(1, ordering: .relaxed)
        return frame
    }

    func size() throws -> Int32 {
        3
    }
}

@main
struct AvailabilityCheck {
    static func main() throws {
        let camera = SwiftCamera()
        let checked = try Probe.check(camera: camera)

        precondition(checked == 1, "C++ gets unavailablePlatform from the method that needs a newer system")
        precondition(camera.captured.load(ordering: .relaxed) == 0, "Swift never enters the unavailable method")
        print("Swift availability passed")
    }
}
