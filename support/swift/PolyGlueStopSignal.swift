import polyglue

extension PolyGlueSupport {
    // Stops the task of a Swift implementation when the other side cancels. The runtime owns the signal and drops it unused when the work ends first.
    package final class StopSignal: Swift.Sendable {
        private let stop: @Sendable () -> Swift.Void

        private init(stop: @escaping @Sendable () -> Swift.Void) {
            self.stop = stop
        }

        package static func arm(_ ticket: polyglue_token, stop: @escaping @Sendable () -> Swift.Void, watch: (polyglue_token, Swift.UnsafeMutablePointer<polyglue_notification>) -> polyglue_status) {
            let root = Swift.Unmanaged.passRetained(PolyGlueSupport.StopSignal(stop: stop))
            let notify: polyglue_notify = { cookie in
                if let cookie {
                    Swift.Unmanaged<PolyGlueSupport.StopSignal>.fromOpaque(cookie).takeUnretainedValue().stop()
                }
            }
            let destroy: polyglue_notify = { cookie in
                if let cookie {
                    Swift.Unmanaged<PolyGlueSupport.StopSignal>.fromOpaque(cookie).release()
                }
            }
            var notification = polyglue_notification(data: root.toOpaque(), notify: notify, destroy: destroy)

            // The runtime refuses the signal of work that has already ended, which leaves nothing to stop.
            if watch(ticket, &notification) != POLYGLUE_OK {
                root.release()
            }
        }
    }
}
