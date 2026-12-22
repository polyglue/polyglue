import polyglue

/// Every interface has one service slot in the process runtime. Any layer can set it, the last implementation set wins and every caller reaches it.
///
/// The generated code adds `set`, `get`, `clear`, `contains`, `notify` and `observe` for each interface.
public enum ServiceRegistry {
    /// The process runtime is created by the first call that needs it and is never closed.
    package static func context() throws -> polyglue_token {
        var token = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_runtime_context(&token, nil))
        return token
    }

    package static func set(_ owner: PolyGlueSupport.Provider, as key: polyglue_service_key) throws {
        try PolyGlueSupport.Provider.check(polyglue_service_set(key, owner.borrow(), nil))
    }

    package static func lookUp(_ key: polyglue_service_key) throws -> polyglue_token {
        var owner = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_service_get(key, &owner, nil))
        return owner
    }

    package static func clear(_ key: polyglue_service_key) throws {
        try PolyGlueSupport.Provider.check(polyglue_service_clear(key, nil))
    }

    package static func contains(_ key: polyglue_service_key) throws -> Swift.Bool {
        var present: Swift.UInt8 = 0
        try PolyGlueSupport.Provider.check(polyglue_service_contains(key, &present, nil))
        return present != 0
    }

    package static func notify(_ key: polyglue_service_key) throws {
        try PolyGlueSupport.Provider.check(polyglue_service_notify(key, nil))
    }

    package static func observe(_ key: polyglue_service_key) throws -> Swift.AsyncStream<Swift.Void> {
        try PolyGlueSupport.ServiceObserver.observe(key, in: context())
    }
}
