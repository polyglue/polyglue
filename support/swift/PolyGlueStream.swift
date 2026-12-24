import Foundation
import polyglue

/// An owning stream of values. A stream from another language is read once with for try await, and a Swift implementation returns its own sequence wrapped in one (section 13).
public final class PolyGlueStream<Element: Swift.Sendable>: Swift.AsyncSequence, @unchecked Swift.Sendable {
    package enum Origin {
        case native(polyglue_token, @Sendable (polyglue_token) throws -> PolyGlueSupport.StreamEvent<Element>)
        case swift(@Sendable () -> PolyGlueStreamIterator<Element>)
    }

    private let lock = Foundation.NSLock()
    private var origin: Origin?

    /// Wraps a Swift sequence, so a Swift implementation can return it to another language, which reads it with backpressure.
    public init<Source: Swift.AsyncSequence & Swift.Sendable>(_ source: Source) where Source.Element == Element {
        origin = .swift {
            var iterator = source.makeAsyncIterator()
            return PolyGlueStreamIterator { try await iterator.next() }
        }
    }

    package init(source: polyglue_token, take: @escaping @Sendable (polyglue_token) throws -> PolyGlueSupport.StreamEvent<Element>) throws {
        origin = .native(source, take)
        try PolyGlueSupport.HostAttachment.shared.hold(source)
    }

    deinit {
        if case .native(let source, _) = origin {
            precondition(polyglue_stream_release(source, nil) == POLYGLUE_OK)
        }
    }

    /// A stream is read once, so a second iteration fails with invalidState.
    public func makeAsyncIterator() -> PolyGlueStreamIterator<Element> {
        switch consume() {
        case .native(let source, let take):
            defer { precondition(polyglue_stream_release(source, nil) == POLYGLUE_OK) }

            do {
                let subscription = try PolyGlueSupport.StreamSubscription(source: source, take: take)
                return PolyGlueStreamIterator { try await subscription.next() }
            } catch {
                return PolyGlueStreamIterator { throw error }
            }
        case .swift(let iterator):
            return iterator()
        case nil:
            return PolyGlueStreamIterator { throw PolyGlueRuntimeError(.invalidState) }
        }
    }

    // A stream moves to its reader or to another language exactly once.
    package func consume() -> Origin? {
        lock.lock()
        defer { lock.unlock() }

        let taken = origin
        origin = nil
        return taken
    }
}
