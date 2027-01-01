import Synchronization

// Records the battery levels a listener receives, from whichever thread delivers them.
final class LevelRecorder: Sendable {
    let levels = Mutex([Int32]())

    var received: [Int32] {
        levels.withLock { $0 }
    }

    func record(_ level: Int32) {
        levels.withLock { $0.append(level) }
    }
}
