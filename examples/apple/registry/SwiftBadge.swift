import Foundation
import Services
import Synchronization

/// The badge of the app icon, which belongs to the main thread and counts how often it is created.
@MainActor
final class SwiftBadge: Badge {
    nonisolated static let created = Atomic<Int>(0)
    private let text: String

    init() {
        precondition(Thread.isMainThread)
        let count = Self.created.add(1, ordering: .relaxed).newValue
        text = "Badge \(count)"
    }

    nonisolated func label() -> String {
        text
    }
}
