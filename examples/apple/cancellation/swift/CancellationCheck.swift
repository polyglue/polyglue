import DownloadsBindings

// Observes the C++ caller's token, which it can read but never cancel.
final class SwiftFetcher: Fetcher, Sendable {
    func fetch(size: Int32, cancellation: PolyGlueCancellationToken) throws -> Int32 {
        try cancellation.isCancellationRequested ? -size : size
    }
}

enum CancellationCheck {
    static func verify(_ condition: Bool, _ message: String) {
        guard condition else {
            fatalError(message)
        }
    }

    static func status(_ body: () async throws -> Void) async -> PolyGlueStatus? {
        do {
            try await body()
            return nil
        } catch let error as PolyGlueRuntimeError {
            return error.status
        } catch is CancellationError {
            // A cancelled async operation ends the way Swift cancellation does.
            return .cancelled
        } catch {
            return .internalError
        }
    }

    static func tokens() async throws {
        let downloads = try ServiceRegistry.get(Downloads.self)
        let source = try PolyGlueCancellationSource()
        verify(try downloads.probe(size: 5, cancellation: source.token) == 5, "A live token lets the provider work")
        verify(try await downloads.download(size: 3, cancellation: source.token) == 3, "An async call carries a live token")
        verify(try downloads.check(fetcher: SwiftFetcher(), cancellation: source.token) == 7, "C++ hands its live token to a Swift implementation")

        source.cancel()
        verify(try source.token.isCancellationRequested, "The source cancels its token")

        // An already cancelled token prevents business entry, so the call fails before C++ runs (section 13.3).
        let probe = await status { _ = try downloads.probe(size: 5, cancellation: source.token) }
        verify(probe == .cancelled, "A pre-cancelled token rejects a synchronous call")

        let check = await status { _ = try downloads.check(fetcher: SwiftFetcher(), cancellation: source.token) }
        verify(check == .cancelled, "A pre-cancelled token rejects a call before it reaches a Swift implementation")

        let rejected = await status { _ = try await downloads.download(size: 3, cancellation: source.token) }
        verify(rejected == .cancelled, "A pre-cancelled token rejects the async work")
    }

    static func later() async throws {
        let downloads = try ServiceRegistry.get(Downloads.self)
        let source = try PolyGlueCancellationSource()
        let task = Task { try await downloads.download(size: 0, cancellation: source.token) }

        while try !downloads.pending() {
            await Task.yield()
        }

        source.cancel()
        verify(try downloads.sawCancellation(), "A later cancellation reaches the pending provider through its token")
        task.cancel()

        let cancelled = await status { _ = try await task.value }
        verify(cancelled == .cancelled, "Cancelling the Swift task cancels the pending operation")

        let mapped = await status {
            try await PolyGlueCancellationSource.withTaskCancellation { token in
                withUnsafeCurrentTask { $0?.cancel() }
                verify(try token.isCancellationRequested, "Task cancellation reaches a mapped token")
                throw PolyGlueRuntimeError(.cancelled)
            }
        }
        verify(mapped == .cancelled, "A mapped token reports the cancelled task")
    }
}

@main
struct Main {
    static func main() async throws {
        try Setup.install()
        try await CancellationCheck.tokens()
        try await CancellationCheck.later()
        print("Swift cancellation passed")
    }
}
