import polyglue

extension Bridge {
    /// Hands a Swift sequence to a stream that another language reads.
    enum StreamWriter<Element: Codec> where Element.Value: Sendable {
        static func start(_ sequence: AsyncThrowingStream<Element.Value, any Error>) throws -> polyglue_token {
            let context = try Attachment.context()
            var created = polyglue_token()
            var source = polyglue_token()
            try Bridge.check { polyglue_stream_create(context, UInt32(POLYGLUE_STREAM_DEFAULT_CAPACITY), &created, &source, $0) }
            let producer = created

            let task = Task {
                await write(sequence, to: producer)
                _ = polyglue_stream_release(producer, nil)
            }

            // A reader that leaves cancels the task, also while the sequence waits for its next item.
            Signal.arm({ task.cancel() }) { polyglue_stream_producer_cancel_watch(producer, $0, nil) }
            return source
        }

        private static func write(_ sequence: AsyncThrowingStream<Element.Value, any Error>, to producer: polyglue_token) async {
            do {
                for try await item in sequence {
                    try await offer(item, to: producer)
                }

                _ = polyglue_stream_end(producer, POLYGLUE_OK, nil)
            } catch {
                fail(producer, error)
            }
        }

        /// Waits until the reader wants the item. No item is dropped.
        private static func offer(_ item: Element.Value, to producer: polyglue_token) async throws {
            while try !accepts(item, producer) {
                try await Signal.wait { polyglue_stream_producer_watch(producer, $0, $1) }
            }
        }

        private static func accepts(_ item: Element.Value, _ producer: polyglue_token) throws -> Swift.Bool {
            try Bridge.withMemory { memory in
                let view = try Element.place(item, memory)

                do {
                    try Bridge.check { polyglue_stream_offer(producer, view, Element.size, $0) }
                    return true
                } catch let error as PolyGlueRuntimeError where error.status == .notReady {
                    return false
                }
            }
        }

        private static func fail(_ producer: polyglue_token, _ error: any Error) {
            let (status, known) = Failure.describe(error)
            var details: OpaquePointer?

            // The reader needs no message for a stream that it cancelled itself.
            if status != POLYGLUE_CANCELLED {
                Failure.publish(&details, status, known)
            }

            if let details {
                _ = polyglue_stream_fail(producer, details, nil)
            } else {
                _ = polyglue_stream_end(producer, status, nil)
            }
        }
    }
}
