import PolyGlueNativeABI

/// Keeps a registered service discoverable until it is unregistered or released.
public final class ServiceRegistration {
    private let token: polyglue_token

    init(taking token: polyglue_token) {
        self.token = token
    }

    deinit {
        let status = polyglue_registration_release(token)
        precondition(status == POLYGLUE_OK || status == POLYGLUE_STALE_HANDLE)
    }

    /// Removes the registration. Removing it again changes nothing.
    public func unregister() throws {
        try PolyGlueProvider.check(polyglue_registry_unregister(token))
    }
}
