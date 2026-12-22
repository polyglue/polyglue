import polyglue

extension PolyGlueSupport {
    // Owns one weak ticket. It never keeps the implementation alive and releases the ticket once.
    package final class WeakHandle: @unchecked Sendable {
        private let ticket: polyglue_token

        package init(taking token: polyglue_token) {
            ticket = token
        }

        // Native code lends a weak ticket only for the current call, so a handle that outlives the call retains it.
        package init(retaining token: polyglue_token) throws {
            var retained = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_weak_retain(token, &retained, nil))
            ticket = retained
        }

        deinit {
            precondition(polyglue_weak_release(ticket, nil) == POLYGLUE_OK)
        }

        package func borrow() -> polyglue_token {
            ticket
        }

        package func retain() throws -> polyglue_token {
            var retained = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_weak_retain(ticket, &retained, nil))
            return retained
        }
    }
}
