import PolyGlueNativeABI

/// Maps each interface to the implementation registered for it, so one layer finds a service another layer provides.
public final class ServiceRegistry {
    private let handle: polyglue_token

    private init(taking handle: polyglue_token) {
        self.handle = handle
    }

    deinit {
        let status = polyglue_registry_release(handle)
        precondition(status == POLYGLUE_OK || status == POLYGLUE_STALE_HANDLE)
    }

    /// The default registry of the context the application selected as its default.
    public static var global: ServiceRegistry {
        get throws {
            var handle = polyglue_token()
            try PolyGlueProvider.check(polyglue_registry_global(&handle))
            return ServiceRegistry(taking: handle)
        }
    }

    /// The default registry of a context or attachment.
    public static func of(_ scope: polyglue_token) throws -> ServiceRegistry {
        var handle = polyglue_token()
        try PolyGlueProvider.check(polyglue_registry_default(scope, &handle))
        return ServiceRegistry(taking: handle)
    }

    /// A new registry in a context, independent of its default registry.
    public static func create(in scope: polyglue_token) throws -> ServiceRegistry {
        var handle = polyglue_token()
        try PolyGlueProvider.check(polyglue_registry_create(scope, &handle))
        return ServiceRegistry(taking: handle)
    }

    /// Ends lookups and registrations in a registry made with `create(in:)`. References already obtained keep working.
    public func close() throws {
        try PolyGlueProvider.check(polyglue_registry_close(handle))
    }

    func reference() throws -> PolyGlueContextReference {
        try PolyGlueContextReference(of: handle)
    }

    func register(_ owner: PolyGlueProvider, as key: polyglue_service_key, policy: RegistrationPolicy) throws -> ServiceRegistration {
        var registration = polyglue_token()
        try PolyGlueProvider.check(polyglue_registry_register(handle, key, owner.borrow(), policy.native, &registration))
        return ServiceRegistration(taking: registration)
    }

    func lookUp(_ key: polyglue_service_key, mode: LookupMode) throws -> polyglue_token {
        var owner = polyglue_token()
        try PolyGlueProvider.check(polyglue_registry_get(handle, key, mode.native, &owner))
        return owner
    }

    func contains(_ key: polyglue_service_key) throws -> Bool {
        var present: Swift.UInt8 = 0
        try PolyGlueProvider.check(polyglue_registry_contains(handle, key, &present))
        return present != 0
    }

    static func key(_ identity: StaticString, contract: polyglue_contract_id, tableSize: Swift.Int) -> polyglue_service_key {
        let view = polyglue_bytes_view(data: identity.utf8Start, size: Swift.UInt64(identity.utf8CodeUnitCount))
        return polyglue_service_key(identity: view, contract: contract, table_size: Swift.UInt32(tableSize))
    }
}
