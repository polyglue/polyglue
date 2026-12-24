import polyglue

extension PolyGlueSupport {
    // Owns one weak ticket. It never keeps the implementation alive and releases the ticket once.
    package final class WeakHandle: @unchecked Sendable {
        private let ticket: polyglue_token

        package init(taking token: polyglue_token) throws {
            ticket = token
            try PolyGlueSupport.HostAttachment.shared.hold(token)
        }

        // Native code lends a weak ticket only for the current call, so a handle that outlives the call retains it.
        package init(retaining token: polyglue_token) throws {
            var retained = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_weak_retain(token, &retained, nil))
            ticket = retained
            try PolyGlueSupport.HostAttachment.shared.hold(retained)
        }

        deinit {
            precondition(polyglue_weak_release(ticket, nil) == POLYGLUE_OK)
        }

        package func borrow() -> polyglue_token {
            ticket
        }

        // A ticket for native code has no holder, because it goes on to another language.
        package func retain() throws -> polyglue_token {
            var retained = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_weak_retain(ticket, &retained, nil))
            return retained
        }
    }
}
