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

    /// The attachment of Swift, which generated code binds every implementation in and holds every reference with.
    package static func host() throws -> polyglue_token {
        try PolyGlueSupport.HostAttachment.shared.scope()
    }

    /// Detaches Swift from the process runtime: clears the services Swift set, ends its observations and waits until native code has released every Swift object and closure it holds. Services that other languages set keep working.
    ///
    /// It blocks the calling thread for at most the time limit and fails with `drainPending` when native code still holds an object. Swift then stays closing, and another call goes on waiting. After a successful close, the references Swift still holds fail with `closedAttachment`, and the next use attaches Swift again.
    public static func close(timeoutMilliseconds: Swift.UInt64) throws {
        try PolyGlueSupport.HostAttachment.shared.close(timeoutMilliseconds: timeoutMilliseconds)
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
        try PolyGlueSupport.ServiceObserver.observe(key, in: host())
    }
}
