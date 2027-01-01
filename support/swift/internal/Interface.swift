import polyglue

extension Bridge {
    package protocol Interface: Reference {
        /// The key of its service, which also tells whether an object implements an interface that extends another one.
        static var key: polyglue_service_key { get }

        static var base: (any Interface.Type)? { get }

        /// The interfaces that extend this one, with the most derived ones first.
        static var derived: [any Interface.Type] { get }
    }

    package static func service(_ name: StaticString) -> polyglue_service_key {
        name.withUTF8Buffer { _ in polyglue_service(UnsafeRawPointer(name.utf8Start).assumingMemoryBound(to: CChar.self)) }
    }
}

extension Bridge.Interface {
    package static var base: (any Bridge.Interface.Type)? {
        nil
    }

    package static var derived: [any Bridge.Interface.Type] {
        []
    }

    package static func read(_ native: polyglue_token) throws -> Value {
        try view(Bridge.Owner(retaining: native, as: Self.self))
    }

    package static func take(_ native: polyglue_token) throws -> Value {
        try view(Bridge.Owner(adopting: native, as: Self.self))
    }

    package static func write(_ value: Value, _ memory: Bridge.Memory) throws -> polyglue_token {
        if let object = value as? NativeObject {
            memory.keep(object)
            return object.storedOwner.token
        }

        if let bridge = (value as? any DerivedInterface)?.derivedBridge as? any Bridge.Interface.Type, bridge.extends(Value.self) {
            return try bridge.lend(any: value, memory)
        }

        return try lend(Bridge.Box(value), memory)
    }

    /// Only the other languages implement an interface whose bridge does not say otherwise.
    package static func implement(_ value: Bridge.Box<Value>) throws -> polyglue_token {
        throw PolyGlueRuntimeError(.invalidArgument)
    }

    /// An object is the most derived interface it implements, so `as?` finds that one.
    private static func view(_ owner: Bridge.Owner) throws -> Value {
        for interface in derived {
            if try owner.supports(interface.key), let value = interface.wrap(owner) as? Value {
                return value
            }
        }

        return wrap(owner)
    }

    private static func extends(_ type: Any.Type) -> Bool {
        base.map { $0.represents(type) || $0.extends(type) } ?? false
    }

    private static func represents(_ type: Any.Type) -> Bool {
        Value.self == type
    }

    private static func lend(any value: Any, _ memory: Bridge.Memory) throws -> polyglue_token {
        guard let value = value as? Value else {
            throw PolyGlueRuntimeError(.invalidArgument)
        }

        return try lend(Bridge.Box(value), memory)
    }
}
