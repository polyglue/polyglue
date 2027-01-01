extension Bridge {
    /// A type of the app, which an adapter converts to its representation.
    package protocol External: Codec {
        associatedtype Representation: Codec

        static func represent(_ value: Value) throws -> Representation.Value
        static func restore(_ representation: Representation.Value) throws -> Value
    }
}

extension Bridge.External {
    package static func read(_ native: Representation.Native) throws -> Value {
        try convert(Representation.read(native), restore)
    }

    package static func take(_ native: Representation.Native) throws -> Value {
        try convert(Representation.take(native), restore)
    }

    package static func write(_ value: Value, _ memory: Bridge.Memory) throws -> Representation.Native {
        try Representation.write(convert(value, represent), memory)
    }

    /// An error of the adapter is a failed conversion with its description.
    private static func convert<Input, Output>(_ input: Input, _ adapter: (Input) throws -> Output) throws -> Output {
        do {
            return try adapter(input)
        } catch let error as PolyGlueRuntimeError {
            throw error
        } catch {
            throw PolyGlueRuntimeError(.conversionFailed, details: PolyGlueErrorDetails(operation: "", phase: "conversion", message: String(describing: error)))
        }
    }
}
