import polyglue

/// The service of each interface: one object that every language of the app reaches. The last object set wins.
public enum ServiceRegistry {
    /// Detaches Swift from the other languages: clears the services Swift set and waits until the other languages release every Swift object and closure.
    ///
    /// It blocks the calling thread for at most the time limit and fails with `drainPending` when one is still held, and another call goes on waiting. Then the objects Swift still holds fail with `closedAttachment`, and the next use attaches Swift again.
    public static func close(timeoutMilliseconds: UInt64) throws {
        try Bridge.Attachment.shared.close(timeoutMilliseconds: timeoutMilliseconds)
    }

    /// Sets the implementation that the IDL names for a service. Only the generated implementations file calls it.
    public static func create(_ service: String, _ implementation: String, _ details: UnsafeMutablePointer<OpaquePointer?>?, _ set: () throws -> Void) -> polyglue_status {
        do {
            try set()
            return POLYGLUE_OK
        } catch {
            let status = (error as? PolyGlueRuntimeError)?.code ?? POLYGLUE_PROVIDER_FAILED
            Bridge.Failure.publish(details, status, PolyGlueErrorDetails(operation: service, phase: "create", message: "Creating \(implementation) for \(service) failed: \(error)"))
            return status
        }
    }

    package static func set<Service: Bridge.Interface>(_ service: Service.Type, _ object: Service.Value) throws {
        try Bridge.withMemory { memory in
            let owner = try Service.write(object, memory)
            try Bridge.check { polyglue_service_set(Service.key, owner, $0) }
        }
    }

    package static func get<Service: Bridge.Interface>(_ service: Service.Type) throws -> Service.Value {
        var owner = polyglue_token()
        try Bridge.check { polyglue_service_get(Service.key, &owner, $0) }
        return Service.wrap(try Bridge.Owner(adopting: owner, as: service))
    }

    package static func clear<Service: Bridge.Interface>(_ service: Service.Type) throws {
        try Bridge.check { polyglue_service_clear(Service.key, $0) }
    }

    package static func contains<Service: Bridge.Interface>(_ service: Service.Type) throws -> Bool {
        var present: UInt8 = 0
        try Bridge.check { polyglue_service_contains(Service.key, &present, $0) }
        return present != 0
    }

    package static func cast<Derived: Bridge.Interface>(_ object: Any, to derived: Derived.Type) throws -> Derived.Value? {
        if let known = object as? Derived.Value {
            return known
        }

        guard let native = object as? NativeObject, try native.storedOwner.supports(Derived.key) else {
            return nil
        }

        return try Derived.read(native.storedOwner.token)
    }
}
