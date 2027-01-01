import PolyGlue
import Subscriptions
import Synchronization

// Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
final class SlowListener: LevelListener, Sendable {
    private let state = Mutex((levels: [Int32](), busy: false, overlapped: false))
    private let refuses: Bool

    init(refuses: Bool = false) {
        self.refuses = refuses
    }

    var levels: [Int32] {
        state.withLock { $0.levels }
    }

    var overlapped: Bool {
        state.withLock { $0.overlapped }
    }

    func receive(level: Int32) async throws {
        state.withLock {
            $0.overlapped = $0.overlapped || $0.busy
            $0.busy = true
        }
        try await Task.sleep(nanoseconds: 2_000_000)
        state.withLock {
            $0.levels.append(level)
            $0.busy = false
        }

        if refuses {
            throw PolyGlueRuntimeError(.providerFailed)
        }
    }
}
