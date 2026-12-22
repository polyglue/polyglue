extension PolyGlueSupport {
    // Runs one direction of a user adapter for an external type. A PolyGlue failure keeps its status, and any other error the adapter throws becomes a conversion failure with its description, so a caller never sees a default value or the adapter's own error type.
    package enum ExternalConversion {
        package static func run<Value>(_ convert: () throws -> Value) throws -> Value {
            do {
                return try convert()
            } catch let error as PolyGlueRuntimeError {
                throw error
            } catch {
                throw PolyGlueRuntimeError(.conversionFailed, details: PolyGlueErrorDetails(operation: "", phase: "conversion", message: Swift.String(describing: error)))
            }
        }
    }
}
