import polyglue

extension PolyGlueSupport {
    // The owner token never changes and is released once, so a provider can cross concurrency domains, for example inside a record that holds a reference.
    package final class Provider: @unchecked Sendable {
        private let owner: polyglue_token

        // Owns a provider that Swift bound, which goes on to native code.
        package init(taking token: polyglue_token) {
            owner = token
        }

        // Swift holds every reference it receives, so a call through one fails with closedAttachment once Swift closes.
        package init(holding token: polyglue_token) throws {
            owner = token
            try PolyGlueSupport.HostAttachment.shared.hold(token)
        }

        // Native code lends a reference only for the current call, so a provider that outlives the call retains it.
        package init(retaining token: polyglue_token) throws {
            var retained = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_provider_retain(token, &retained, nil))
            owner = retained
            try PolyGlueSupport.HostAttachment.shared.hold(retained)
        }

        deinit {
            precondition(polyglue_provider_release(owner, nil) == POLYGLUE_OK)
        }

        package func borrow() -> polyglue_token {
            owner
        }

        // A reference can be viewed as a derived interface only when its provider advertises that interface.
        package func supports(_ contract: polyglue_contract_id, tableSize: Swift.UInt32) throws -> Swift.Bool {
            let status = polyglue_provider_supports(owner, contract, tableSize, nil)

            if status == POLYGLUE_INCOMPATIBLE_CONTRACT {
                return false
            }

            try PolyGlueSupport.Provider.check(status)
            return true
        }

        package static func check(_ status: polyglue_status) throws {
            if status != POLYGLUE_OK {
                throw PolyGlueRuntimeError(code: status)
            }
        }

        // A failed call carries the details the other side published, and a successful call never leaves any.
        package static func check(_ status: polyglue_status, details: Swift.OpaquePointer?) throws {
            let adopted = PolyGlueSupport.ErrorDetails.adopt(details)

            if status != POLYGLUE_OK {
                throw PolyGlueRuntimeError(code: status, details: adopted)
            }
        }
    }
}
