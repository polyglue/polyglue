import Foundation
import polyglue

extension Bridge {
    /// Reads a stream of another language and asks for one item at a time. The sequence that Swift code reads keeps it alive.
    final class StreamReader<Element: Codec>: @unchecked Sendable {
        private let source: polyglue_token
        private let lock = NSLock()
        private var subscription: polyglue_token?
        private var reading = false
        private var requested = false
        private var finished = false

        init(_ source: polyglue_token) throws {
            self.source = source
            try Attachment.shared.hold(source)
        }

        deinit {
            if let subscription {
                _ = polyglue_stream_release(subscription, nil)
            }

            _ = polyglue_stream_release(source, nil)
        }

        func next() async throws -> Element.Value? {
            let subscription = try begin()
            defer { lock.withLock { reading = false } }

            if finished {
                return nil
            }

            do {
                return try await read(subscription)
            } catch {
                // A read that fails also stops the producer, such as an item that cannot be converted.
                finished = true
                _ = polyglue_stream_cancel(subscription, nil)
                throw error
            }
        }

        /// One task reads a stream at a time, and the first one subscribes.
        private func begin() throws -> polyglue_token {
            try lock.withLock {
                guard !reading else {
                    throw PolyGlueRuntimeError(.invalidState)
                }

                let current = try subscription ?? subscribe()
                subscription = current
                reading = true
                return current
            }
        }

        private func subscribe() throws -> polyglue_token {
            var token = polyglue_token()
            try Bridge.check { polyglue_stream_subscribe(source, &token, $0) }

            do {
                try Attachment.shared.hold(token)
            } catch {
                _ = polyglue_stream_release(token, nil)
                throw error
            }

            return token
        }

        private func read(_ subscription: polyglue_token) async throws -> Element.Value? {
            if !requested {
                try Bridge.check { polyglue_stream_request(subscription, 1, $0) }
                requested = true
            }

            while true {
                do {
                    let item = try Failure.cancellable { try take(subscription) }
                    requested = false
                    finished = item == nil
                    return item
                } catch let error as PolyGlueRuntimeError where error.status == .notReady {
                    // Cancelling the task ends the stream, which wakes the wait.
                    try await withTaskCancellationHandler {
                        try await Signal.wait { polyglue_stream_watch(subscription, $0, $1) }
                    } onCancel: {
                        _ = polyglue_stream_cancel(subscription, nil)
                    }
                }
            }
        }

        private func take(_ subscription: polyglue_token) throws -> Element.Value? {
            try Bridge.withMemory { memory in
                let native = memory.slot(Element.Native.self)
                var owner = polyglue_token()
                var present: UInt8 = 0
                try Bridge.check { polyglue_stream_take(subscription, &present, native, Element.size, &owner, $0) }
                return present == 0 ? nil : try Element.adopt(native.pointee, &owner)
            }
        }
    }
}
