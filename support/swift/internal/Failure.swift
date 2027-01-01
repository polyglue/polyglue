import polyglue

extension Bridge {
    /// Failures between Swift errors and the C API.
    package enum Failure {
        static func check(_ status: polyglue_status, _ details: OpaquePointer?) throws {
            let known = adopt(details)

            if status != POLYGLUE_OK {
                throw PolyGlueRuntimeError(code: status, details: known)
            }
        }

        /// An async call that was cancelled fails like a cancelled task.
        static func cancellable<Output>(_ body: () throws -> Output) throws -> Output {
            do {
                return try body()
            } catch let error as PolyGlueRuntimeError where error.status == .cancelled {
                throw CancellationError()
            }
        }

        /// Reports the error of a Swift implementation. The failure of a nested call keeps its own details, and the caller names the operation of any other one.
        static func report(_ error: any Error, _ details: Details?) -> polyglue_status {
            let (status, known) = describe(error)
            publish(details, status, known)
            return status
        }

        /// A success is no failure, and the statuses of a wait never end a call, so an implementation that throws one failed.
        static func describe(_ error: any Error) -> (polyglue_status, PolyGlueErrorDetails) {
            if error is CancellationError {
                return (POLYGLUE_CANCELLED, PolyGlueErrorDetails(operation: "", phase: "provider", message: "The operation was cancelled"))
            }

            guard let failure = error as? PolyGlueRuntimeError else {
                return (POLYGLUE_PROVIDER_FAILED, PolyGlueErrorDetails(operation: "", phase: "provider", message: String(describing: error)))
            }

            let phase = failure.details?.phase ?? ""
            let known = PolyGlueErrorDetails(operation: failure.details?.operation ?? "", phase: phase.isEmpty ? "provider" : phase, message: failure.description)
            return ([.ok, .drainPending, .notReady].contains(failure.status) ? POLYGLUE_PROVIDER_FAILED : failure.code, known)
        }

        static func publish(_ details: Details?, _ status: polyglue_status, _ known: PolyGlueErrorDetails) {
            withMemory { memory in
                polyglue_error_details_publish(details, status, Text.write(known.operation, memory), Text.write(known.phase, memory), Text.write(known.message, memory))
            }
        }

        static func message(_ operation: String, _ error: any Error) -> String {
            guard let failure = error as? PolyGlueRuntimeError else {
                return "\(operation) failed: \(error)"
            }

            guard let details = failure.details else {
                return "\(operation) failed with \(failure.status) (\(failure.code))"
            }

            // A nested call can fail inside the operation, so its name follows.
            let source = details.operation.isEmpty || details.operation == operation ? "" : " in \(details.operation)"
            let phase = details.phase.isEmpty ? "" : " during \(details.phase)"
            return "\(operation) failed\(source)\(phase) with \(failure.status) (\(failure.code)): \(details.message)"
        }

        private static func adopt(_ details: OpaquePointer?) -> PolyGlueErrorDetails? {
            guard let details else {
                return nil
            }

            defer { polyglue_error_details_destroy(details) }
            return PolyGlueErrorDetails(operation: text(polyglue_error_details_operation(details)), phase: text(polyglue_error_details_phase(details)), message: text(polyglue_error_details_message(details)))
        }

        private static func text(_ view: polyglue_bytes_view) -> String {
            String(decoding: UnsafeBufferPointer(start: view.data, count: Int(view.size)), as: UTF8.self)
        }
    }
}
