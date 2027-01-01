import polyglue

/// Names an object without keeping it alive.
public struct PolyGlueWeakRef<Target>: Sendable {
    package let owner: Bridge.WeakOwner
    private let open: @Sendable (polyglue_token) throws -> Target?

    package init(_ owner: Bridge.WeakOwner, open: @escaping @Sendable (polyglue_token) throws -> Target?) {
        self.owner = owner
        self.open = open
    }

    /// Names an object that another language implements, such as one that a call returned. An object implemented in Swift fails with `invalidArgument`, because Swift can hold it with `weak`.
    public init(_ strong: Target) throws {
        guard let object = strong as? NativeObject else {
            throw PolyGlueRuntimeError(.invalidArgument)
        }

        let bridge = object.storedOwner.bridge
        self.init(try Bridge.WeakOwner(weakening: object.storedOwner)) { try bridge.adopt($0) as? Target }
    }

    /// The object while it lives, or nil after its last owner has gone.
    public func lock() throws -> Target? {
        var strong = polyglue_token()
        var present: UInt32 = 0
        try Bridge.check { polyglue_weak_upgrade(owner.token, &strong, &present, $0) }

        return present == 0 ? nil : try open(strong)
    }
}
