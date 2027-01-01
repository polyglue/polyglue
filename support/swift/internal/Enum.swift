extension Bridge {
    /// An enum or a set of flags.
    package enum Enum<Value: RawRepresentable>: Codec {
        package static func read(_ native: Value.RawValue) throws -> Value {
            guard let value = Value(rawValue: native) else {
                throw PolyGlueRuntimeError(.invalidDescriptor)
            }

            return value
        }

        package static func write(_ value: Value, _ memory: Memory) -> Value.RawValue {
            value.rawValue
        }
    }
}
