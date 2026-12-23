import polyglue

extension PolyGlueSupport {
    // A stream wakeup is owned by the runtime notification, so a late wakeup never touches a finished wait. The runtime destroys a notification once, after its signal when there is one, so the state needs no lock.
    package final class StreamSignal: @unchecked Swift.Sendable {
        private let ready: @Sendable () -> Swift.Void
        private var signalled = false

        private init(ready: @escaping @Sendable () -> Swift.Void) {
            self.ready = ready
        }

        // A cancelled stream drops the notification without a signal, so the drop wakes the waiter instead and the next read reports the cancellation.
        private func signal() {
            guard !signalled else {
                return
            }

            signalled = true
            ready()
        }

        package static func wait(for ticket: polyglue_token, watch: (polyglue_token, Swift.UnsafeMutablePointer<polyglue_notification>) -> polyglue_status) async throws {
            try await Swift.withCheckedThrowingContinuation { (continuation: Swift.CheckedContinuation<Swift.Void, any Swift.Error>) in
                // A cancellation can notify inline while holding Swift task locks, so the waiter resumes from a new task.
                let root = Swift.Unmanaged.passRetained(PolyGlueSupport.StreamSignal { Swift.Task { continuation.resume() } })
                let notify: polyglue_notify = { cookie in
                    if let cookie {
                        Swift.Unmanaged<PolyGlueSupport.StreamSignal>.fromOpaque(cookie).takeUnretainedValue().signal()
                    }
                }
                let destroy: polyglue_notify = { cookie in
                    if let cookie {
                        Swift.Unmanaged<PolyGlueSupport.StreamSignal>.fromOpaque(cookie).takeRetainedValue().signal()
                    }
                }
                var notification = polyglue_notification(data: root.toOpaque(), notify: notify, destroy: destroy)
                let status = watch(ticket, &notification)

                if status != POLYGLUE_OK {
                    root.release()
                    continuation.resume(throwing: PolyGlueRuntimeError(code: status))
                }
            }
        }
    }
}
