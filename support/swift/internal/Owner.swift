import polyglue

extension Bridge {
    /// One reference to an object or a callback of another language, which it releases.
    package final class Owner: Sendable {
        package let token: polyglue_token
        let bridge: any Reference.Type

        /// Takes over a reference that a call returned. A call through it fails once Swift closes.
        init(adopting token: polyglue_token, as bridge: any Reference.Type) throws {
            self.token = token
            self.bridge = bridge
            try Attachment.shared.hold(token)
        }

        /// Keeps a reference that the other side lends.
        convenience init(retaining token: polyglue_token, as bridge: any Reference.Type) throws {
            var retained = polyglue_token()
            try Bridge.check { polyglue_provider_retain(token, &retained, $0) }
            try self.init(adopting: retained, as: bridge)
        }

        deinit {
            _ = polyglue_provider_release(token, nil)
        }

        func supports(_ key: polyglue_service_key) throws -> Swift.Bool {
            var details: OpaquePointer?
            let status = polyglue_provider_supports(token, key.contract, key.tableSize, &details)

            do {
                try Failure.check(status, details)
                return true
            } catch let error as PolyGlueRuntimeError where error.status == .incompatibleContract {
                return false
            }
        }
    }
}
