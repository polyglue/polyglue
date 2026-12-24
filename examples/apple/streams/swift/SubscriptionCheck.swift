import PolyGlue
import Synchronization
import polyglue

// Reads a stream whose items never convert, as a throwing adapter makes them. It compiles into the package of the generated modules, because only generated code wraps a native stream.
@main
struct SubscriptionCheck {
    static func main() async throws {
        var producer = polyglue_token()
        var source = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_stream_create(ServiceRegistry.context(), 1, &producer, &source, nil))
        let stopped = Mutex(false)

        PolyGlueSupport.StopSignal.arm(producer, stop: { stopped.withLock { $0 = true } }) { polyglue_stream_producer_cancel_watch($0, $1, nil) }
        var iterator = try PolyGlueStream<Swift.Int64>(source: source) { _ in throw PolyGlueRuntimeError(.conversionFailed) }.makeAsyncIterator()

        do {
            _ = try await iterator.next()
            fatalError("An item that does not convert fails the read")
        } catch let error as PolyGlueRuntimeError {
            guard error.status == .conversionFailed else {
                fatalError("The read fails with the error of the conversion")
            }
        }

        guard try await iterator.next() == nil, stopped.withLock({ $0 }) else {
            fatalError("A failed conversion ends the stream and stops its producer")
        }

        precondition(polyglue_stream_release(producer, nil) == POLYGLUE_OK)
        print("Swift subscription passed")
    }
}
