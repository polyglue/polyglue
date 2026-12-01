import polyglue

extension PolyGlueSupport {
    // The owner token never changes and is released once, so a provider can cross concurrency domains, for example inside a record that holds a reference.
    package final class Provider: @unchecked Sendable {
        private let owner: polyglue_token

        package init(taking token: polyglue_token) {
            owner = token
        }

        // Native code lends a reference only for the current call, so a provider that outlives the call retains it.
        package init(retaining token: polyglue_token) throws {
            var retained = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_provider_retain(token, &retained))
            owner = retained
        }

        deinit {
            precondition(polyglue_provider_release(owner) == POLYGLUE_OK)
        }

        package func borrow() -> polyglue_token {
            owner
        }

        package static func check(_ status: polyglue_status) throws {
            if status != POLYGLUE_OK {
                throw PolyGlueRuntimeError(code: status)
            }
        }
    }
}
