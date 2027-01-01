import polyglue

/// What the generated code of a module calls. An app never needs it.
package enum Bridge {
    /// Where a C function writes the details of its failure.
    package typealias Details = UnsafeMutablePointer<OpaquePointer?>

    /// The memory of one call, which lives until the body ends.
    package static func withMemory<Output>(_ body: (Memory) throws -> Output) rethrows -> Output {
        let memory = Memory()
        return try withExtendedLifetime(memory) { try body(memory) }
    }

    /// Runs a C function and throws what it reports.
    package static func check(_ body: (Details) throws -> polyglue_status) throws {
        var details: OpaquePointer?
        let status = try body(&details)
        try Failure.check(status, details)
    }

    /// Calls a method without a result.
    package static func call(_ body: (Memory, Details) throws -> polyglue_status) throws {
        try withMemory { memory in
            try check { try body(memory, $0) }
        }
    }

    /// Calls a method whose result borrows nothing.
    package static func call<Result: Codec>(_ result: Result.Type, _ body: (Memory, UnsafeMutablePointer<Result.Native>, Details) throws -> polyglue_status) throws -> Result.Value {
        try withMemory { memory in
            let native = memory.slot(Result.Native.self)
            try check { try body(memory, native, $0) }
            return try Result.take(native.pointee)
        }
    }

    /// Calls a method whose result borrows from memory that Swift releases.
    package static func call<Result: Codec>(_ result: Result.Type, _ body: (Memory, UnsafeMutablePointer<Result.Native>, UnsafeMutablePointer<polyglue_token>, Details) throws -> polyglue_status) throws -> Result.Value {
        try withMemory { memory in
            let native = memory.slot(Result.Native.self)
            var owner = polyglue_token()
            try check { try body(memory, native, &owner, $0) }
            defer { polyglue_value_clear(&owner) }
            return try Result.read(native.pointee)
        }
    }

    /// Starts an async method and waits for its result. Cancelling the task cancels the call.
    package static func start<Result: Codec>(_ result: Result.Type, _ body: (Memory, UnsafeMutablePointer<polyglue_token>, Details) throws -> polyglue_status) async throws -> Result.Value {
        try Task.checkCancellation()
        var started = polyglue_token()

        try withMemory { memory in
            try Failure.cancellable { try check { try body(memory, &started, $0) } }
        }

        let operation = started
        defer { _ = polyglue_async_operation_release(operation, nil) }

        try await withTaskCancellationHandler {
            try await Signal.wait { polyglue_async_watch(operation, $0, $1) }
        } onCancel: {
            _ = polyglue_async_cancel(operation, nil)
        }

        return try Failure.cancellable { try takeResult(of: operation, as: result) }
    }

    /// Runs a method of the IDL that has no way to report a failure, which then stops the app.
    package static func unfailing<Output>(_ operation: String, _ body: () throws -> Output) -> Output {
        do {
            return try body()
        } catch {
            fatalError(Failure.message(operation, error))
        }
    }

    /// The bits of a number, where every NaN is one value and +0 is not -0.
    package static func exact(_ value: Double) -> UInt64 {
        value.isNaN ? Double.nan.bitPattern : value.bitPattern
    }

    package static func exact(_ value: Float) -> UInt32 {
        value.isNaN ? Float.nan.bitPattern : value.bitPattern
    }

    private static func takeResult<Result: Codec>(of operation: polyglue_token, as result: Result.Type) throws -> Result.Value {
        try withMemory { memory in
            let native = memory.slot(Result.Native.self)
            var owner = polyglue_token()
            try check { polyglue_async_take(operation, Result.size == 0 ? nil : native, Result.size, &owner, $0) }
            return try Result.adopt(native.pointee, &owner)
        }
    }
}
