import Synchronization

/// Carries the end of an async work to the thread that waits for it.
final class SwiftOutcome: Sendable {
    private let stored = Mutex<Result<Void, any Error>>(.success(()))

    func record(_ work: @Sendable () async throws -> Void) async {
        do {
            try await work()
        } catch {
            stored.withLock { $0 = .failure(error) }
        }
    }

    func get() throws {
        try stored.withLock { $0 }.get()
    }
}
