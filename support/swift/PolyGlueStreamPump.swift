import polyglue

extension PolyGlueSupport {
    // Hands a stream to native code: a native stream moves through unchanged, and a Swift sequence feeds a new native stream from its own task.
    package enum StreamPump {
        package static func source<Element: Swift.Sendable>(_ stream: PolyGlueStream<Element>, offer: @escaping @Sendable (polyglue_token, Element) throws -> polyglue_status) throws -> polyglue_token {
            switch stream.consume() {
            case .native(let source, _):
                return source
            case .swift(let makeIterator):
                var producer = polyglue_token()
                var source = polyglue_token()
                try PolyGlueSupport.Provider.check(polyglue_stream_create(try ServiceRegistry.context(), Swift.UInt32(POLYGLUE_STREAM_DEFAULT_CAPACITY), &producer, &source, nil))
                let ticket = producer

                let task = Swift.Task {
                    var iterator = makeIterator()
                    let (status, message) = await pump(&iterator, into: ticket, offer: offer)

                    // A consumer that cancelled has already ended the stream, so only the producer's own outcome is reported, with the message of its failure.
                    end(ticket, status, message)
                    precondition(polyglue_stream_release(ticket, nil) == POLYGLUE_OK)
                }

                // A reader that leaves cancels the task, so a sequence that waits for its next item stops as well.
                PolyGlueSupport.StopSignal.arm(ticket, stop: { task.cancel() }) { polyglue_stream_producer_cancel_watch($0, $1, nil) }

                return source
            case nil:
                throw PolyGlueRuntimeError(.invalidState)
            }
        }

        // Without memory for the message the stream still ends with the status.
        private static func end(_ producer: polyglue_token, _ status: polyglue_status, _ message: Swift.String?) {
            var details: Swift.OpaquePointer?

            if let message {
                PolyGlueSupport.ErrorDetails.publish(&details, status, operation: "", phase: "provider", message: message)
            }

            guard let details else {
                _ = polyglue_stream_end(producer, status, nil)
                return
            }

            _ = polyglue_stream_fail(producer, details, nil)
        }

        // Waits for demand and capacity instead of dropping an item, and stops when the consumer cancels. A failure returns its message with its status.
        private static func pump<Element: Swift.Sendable>(_ iterator: inout PolyGlueStreamIterator<Element>, into producer: polyglue_token, offer: @Sendable (polyglue_token, Element) throws -> polyglue_status) async -> (polyglue_status, Swift.String?) {
            do {
                while let element = try await iterator.next() {
                    var status = try offer(producer, element)

                    while status == POLYGLUE_NOT_READY {
                        try await PolyGlueSupport.StreamSignal.wait(for: producer) { polyglue_stream_producer_watch($0, $1, nil) }
                        status = try offer(producer, element)
                    }

                    if status != POLYGLUE_OK {
                        return (status, nil)
                    }
                }

                return (POLYGLUE_OK, nil)
            } catch let error as PolyGlueRuntimeError {
                return (error.status == .ok ? POLYGLUE_PROVIDER_FAILED : error.code, error.description)
            } catch is Swift.CancellationError {
                return (POLYGLUE_CANCELLED, nil)
            } catch {
                return (POLYGLUE_PROVIDER_FAILED, Swift.String(describing: error))
            }
        }
    }
}
