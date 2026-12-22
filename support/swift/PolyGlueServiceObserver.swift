import polyglue

extension PolyGlueSupport {
    /// Turns the change signals of one service slot into an `AsyncStream`. The stream yields once at the start, so the consumer can read the current values, and signals that arrive while the consumer is busy collapse into one element.
    package final class ServiceObserver: Swift.Sendable {
        private let continuation: Swift.AsyncStream<Swift.Void>.Continuation

        private init(continuation: Swift.AsyncStream<Swift.Void>.Continuation) {
            self.continuation = continuation
        }

        package static func observe(_ key: polyglue_service_key, in context: polyglue_token) throws -> Swift.AsyncStream<Swift.Void> {
            let (stream, continuation) = Swift.AsyncStream<Swift.Void>.makeStream(bufferingPolicy: .bufferingNewest(1))
            let root = Swift.Unmanaged.passRetained(PolyGlueSupport.ServiceObserver(continuation: continuation))
            let notify: polyglue_notify = { cookie in
                if let cookie {
                    Swift.Unmanaged<PolyGlueSupport.ServiceObserver>.fromOpaque(cookie).takeUnretainedValue().continuation.yield()
                }
            }
            let destroy: polyglue_notify = { cookie in
                if let cookie {
                    // The runtime drops the observer when the iteration ends or when Swift detaches, and the stream ends in both cases.
                    let observer = Swift.Unmanaged<PolyGlueSupport.ServiceObserver>.fromOpaque(cookie).takeRetainedValue()
                    observer.continuation.finish()
                }
            }
            var notification = polyglue_notification(data: root.toOpaque(), notify: notify, destroy: destroy)
            var observation = polyglue_token()
            let status = polyglue_service_observe(context, key, &notification, &observation, nil)

            guard status == POLYGLUE_OK else {
                root.release()
                continuation.finish()
                throw PolyGlueRuntimeError(code: status)
            }

            // Ending the iteration closes the observation, so a task that stops listening releases it.
            let handle = observation
            continuation.onTermination = { _ in
                precondition(polyglue_service_observation_close(handle, nil) == POLYGLUE_OK)
            }

            continuation.yield()
            return stream
        }
    }
}
