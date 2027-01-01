import polyglue

extension Bridge {
    /// One weak reference to an object, which it releases.
    package final class WeakOwner: Sendable {
        let token: polyglue_token

        init(adopting token: polyglue_token) throws {
            self.token = token
            try Attachment.shared.hold(token)
        }

        convenience init(retaining token: polyglue_token) throws {
            var retained = polyglue_token()
            try Bridge.check { polyglue_weak_retain(token, &retained, $0) }
            try self.init(adopting: retained)
        }

        convenience init(weakening owner: Owner) throws {
            var weak = polyglue_token()
            try Bridge.check { polyglue_provider_weaken(owner.token, &weak, $0) }
            try self.init(adopting: weak)
        }

        deinit {
            _ = polyglue_weak_release(token, nil)
        }
    }
}
