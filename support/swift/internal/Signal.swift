import polyglue

extension Bridge {
    /// A closure that the runtime calls once, or drops when there is nothing left to tell.
    final class Signal: @unchecked Sendable {
        private let run: @Sendable () -> Void
        private let runsWhenDropped: Swift.Bool
        private var finished = false

        private init(runsWhenDropped: Swift.Bool, _ run: @escaping @Sendable () -> Void) {
            self.run = run
            self.runsWhenDropped = runsWhenDropped
        }

        /// Runs the closure when the signal comes. The runtime refuses it when the work has already ended.
        static func arm(_ run: @escaping @Sendable () -> Void, _ watch: (UnsafeMutablePointer<polyglue_notification>) -> polyglue_status) {
            _ = send(Signal(runsWhenDropped: false, run), watch)
        }

        /// Waits for the signal. A dropped one also ends the wait, and then the next call says why.
        static func wait(_ watch: (UnsafeMutablePointer<polyglue_notification>, Details) -> polyglue_status) async throws {
            try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, any Error>) in
                // A cancellation can signal while Swift holds locks of the task, so a new task resumes the waiting one.
                let signal = Signal(runsWhenDropped: true) { Task { continuation.resume() } }

                do {
                    try Bridge.check { details in send(signal) { watch($0, details) } }
                } catch {
                    continuation.resume(throwing: error)
                }
            }
        }

        private static func send(_ signal: Signal, _ watch: (UnsafeMutablePointer<polyglue_notification>) -> polyglue_status) -> polyglue_status {
            let root = Unmanaged.passRetained(signal)
            var notification = polyglue_notification(data: root.toOpaque(), notify: { Signal.notify($0) }, destroy: { Signal.destroy($0) })
            let status = watch(&notification)

            if status != POLYGLUE_OK {
                root.release()
            }

            return status
        }

        private static func notify(_ data: UnsafeMutableRawPointer?) {
            data.map { Unmanaged<Signal>.fromOpaque($0).takeUnretainedValue().finish() }
        }

        private static func destroy(_ data: UnsafeMutableRawPointer?) {
            guard let data else {
                return
            }

            let signal = Unmanaged<Signal>.fromOpaque(data).takeRetainedValue()

            if signal.runsWhenDropped {
                signal.finish()
            }
        }

        /// The runtime destroys a signal after it gave it, so the two never run at the same time.
        private func finish() {
            guard !finished else {
                return
            }

            finished = true
            run()
        }
    }
}
