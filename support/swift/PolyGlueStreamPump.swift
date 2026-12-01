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
                try PolyGlueSupport.Provider.check(polyglue_stream_create(try ServiceRegistry.context(), Swift.UInt32(POLYGLUE_STREAM_DEFAULT_CAPACITY), &producer, &source))
                let ticket = producer

                Swift.Task {
                    var iterator = makeIterator()
                    let status = await pump(&iterator, into: ticket, offer: offer)

                    // A consumer that cancelled has already ended the stream, so only the producer's own outcome is reported.
                    _ = polyglue_stream_end(ticket, status)
                    precondition(polyglue_stream_release(ticket) == POLYGLUE_OK)
                }

                return source
            case nil:
                throw PolyGlueRuntimeError(.invalidState)
            }
        }

        // Waits for demand and capacity instead of dropping an item, and stops when the consumer cancels.
        private static func pump<Element: Swift.Sendable>(_ iterator: inout PolyGlueStreamIterator<Element>, into producer: polyglue_token, offer: @Sendable (polyglue_token, Element) throws -> polyglue_status) async -> polyglue_status {
            do {
                while let element = try await iterator.next() {
                    var status = try offer(producer, element)

                    while status == POLYGLUE_NOT_READY {
                        try await PolyGlueSupport.StreamSignal.wait(for: producer) { polyglue_stream_producer_watch($0, $1) }
                        status = try offer(producer, element)
                    }

                    if status != POLYGLUE_OK {
                        return status
                    }
                }

                return POLYGLUE_OK
            } catch let error as PolyGlueRuntimeError {
                return error.status == .ok ? POLYGLUE_PROVIDER_FAILED : error.code
            } catch is Swift.CancellationError {
                return POLYGLUE_CANCELLED
            } catch {
                return POLYGLUE_PROVIDER_FAILED
            }
        }
    }
}
