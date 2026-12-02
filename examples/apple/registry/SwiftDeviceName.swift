import Services
import Synchronization

/// Names the device the app runs on. The IDL names this class, so the first call from any language creates it and the app never sets it.
final class SwiftDeviceName: DeviceName, Sendable {
    /// How many device names the app created, so the check can prove there is one.
    static let created = Atomic<Int>(0)

    private let number: Int

    init() {
        number = Self.created.add(1, ordering: .relaxed).newValue
    }

    func name() throws -> String {
        "Swift device \(number)"
    }
}
