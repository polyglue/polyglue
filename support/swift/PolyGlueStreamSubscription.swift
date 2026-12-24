import polyglue

extension PolyGlueSupport {
    // Owns one subscription to a native stream and asks for one item before each read, which is the backpressure the stream follows.
    package final class StreamSubscription<Element: Swift.Sendable> {
        private let subscription: polyglue_token
        private let take: (polyglue_token) throws -> PolyGlueSupport.StreamEvent<Element>
        private var requested = false
        private var finished = false

        package init(source: polyglue_token, take: @escaping (polyglue_token) throws -> PolyGlueSupport.StreamEvent<Element>) throws {
            var subscription = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_stream_subscribe(source, &subscription, nil))
            self.subscription = subscription
            self.take = take
            try PolyGlueSupport.HostAttachment.shared.hold(subscription)
        }

        deinit {
            precondition(polyglue_stream_release(subscription, nil) == POLYGLUE_OK)
        }

        package func next() async throws -> Element? {
            if finished {
                return nil
            }

            do {
                return try await read()
            } catch {
                // A read that fails without the end of the stream, such as an item that cannot be converted, stops the producer and ends the stream.
                if !finished {
                    finished = true
                    _ = polyglue_stream_cancel(subscription, nil)
                }

                throw error
            }
        }

        private func read() async throws -> Element? {
            if !requested {
                try PolyGlueSupport.Provider.check(polyglue_stream_request(subscription, 1, nil))
                requested = true
            }

            let ticket = subscription

            while true {
                switch try take(ticket) {
                case .notReady:
                    // Cancelling the waiting task cancels the subscription, which ends the stream and wakes the wait.
                    try await Swift.withTaskCancellationHandler {
                        try await PolyGlueSupport.StreamSignal.wait(for: ticket) { polyglue_stream_watch($0, $1, nil) }
                    } onCancel: {
                        _ = polyglue_stream_cancel(ticket, nil)
                    }
                case .item(let element):
                    requested = false
                    return element
                case .end(let status, let details):
                    finished = true

                    if status == .cancelled {
                        throw Swift.CancellationError()
                    }

                    if status != .ok {
                        throw PolyGlueRuntimeError(status, details: details)
                    }

                    return nil
                }
            }
        }
    }
}
