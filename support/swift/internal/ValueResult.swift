import polyglue

extension Bridge {
    /// A result whose error is a value, such as a text.
    package enum ValueResult<Success: Codec, Failure: Codec>: Codec where Success.Value: Sendable, Failure.Value: Sendable {
        package static func read(_ native: polyglue_result) throws -> PolyGlueResult<Success.Value, Failure.Value> {
            try native.failed == 0 ? .success(Success.payload(native.value)) : .failure(Failure.payload(native.value))
        }

        package static func write(_ value: PolyGlueResult<Success.Value, Failure.Value>, _ memory: Memory) throws -> polyglue_result {
            switch value {
            case .success(let success):
                polyglue_result(failed: 0, value: try Success.place(success, memory))
            case .failure(let error):
                polyglue_result(failed: 1, value: try Failure.place(error, memory))
            }
        }
    }
}
