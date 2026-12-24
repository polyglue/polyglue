import polyglue

/// Names an implementation without keeping it alive. `lock()` returns it while it lives, or nil after its last owner has gone.
public struct PolyGlueWeakRef<PolyGlueTarget>: @unchecked Swift.Sendable {
    private let handle: PolyGlueSupport.WeakHandle?
    private let open: @Sendable (PolyGlueSupport.Provider) throws -> PolyGlueTarget

    package init(handle: PolyGlueSupport.WeakHandle?, open: @escaping @Sendable (PolyGlueSupport.Provider) throws -> PolyGlueTarget) {
        self.handle = handle
        self.open = open
    }

    // Only a reference that crosses as a provider can be weakened, such as one received from another language.
    package init(weakening strong: PolyGlueTarget, open: @escaping @Sendable (PolyGlueSupport.Provider) throws -> PolyGlueTarget) throws {
        guard let backed = strong as? any PolyGlueSupport.ProviderBacked else {
            throw PolyGlueRuntimeError(code: POLYGLUE_INVALID_ARGUMENT)
        }

        var weak = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_provider_weaken(backed.polyglueProvider.borrow(), &weak, nil))
        self.init(handle: try PolyGlueSupport.WeakHandle(taking: weak), open: open)
    }

    /// Whether this reference names no implementation at all.
    public var isEmpty: Swift.Bool {
        handle == nil
    }

    /// The implementation while it lives, or nil after its last owner has gone.
    public func lock() throws -> PolyGlueTarget? {
        guard let handle else {
            return nil
        }

        var owner = polyglue_token()
        var present: Swift.UInt32 = 0
        try PolyGlueSupport.Provider.check(polyglue_weak_upgrade(handle.borrow(), &owner, &present, nil))

        if present == 0 {
            return nil
        }

        return try open(PolyGlueSupport.Provider(holding: owner))
    }

    package func borrow() -> polyglue_token {
        handle?.borrow() ?? polyglue_token()
    }

    // A reference returned to native code transfers its own retained ticket, so the caller releases it.
    package func transfer() throws -> polyglue_token {
        try handle?.retain() ?? polyglue_token()
    }
}
