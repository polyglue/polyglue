import Darwin
import Synchronization

/// Remembers the thread that a callback ran on.
final class SwiftThread: Sendable {
    private let stored = Atomic<UInt64>(0)

    /// Names the thread that runs the current code.
    static var current: UInt64 {
        var identifier: UInt64 = 0
        pthread_threadid_np(nil, &identifier)
        return identifier
    }

    var recorded: UInt64 {
        stored.load(ordering: .sequentiallyConsistent)
    }

    func record() {
        stored.store(Self.current, ordering: .sequentiallyConsistent)
    }
}
