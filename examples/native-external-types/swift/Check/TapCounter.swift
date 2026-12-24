import Foundation

// Counts the taps of one marker, which may come from any thread.
final class TapCounter: @unchecked Swift.Sendable {
    private let lock = NSLock()
    private var taps: Swift.Int32 = 0

    var total: Swift.Int32 {
        lock.lock()
        defer { lock.unlock() }

        return taps
    }

    func count() -> Swift.Int32 {
        lock.lock()
        defer { lock.unlock() }

        taps += 1
        return taps
    }
}
