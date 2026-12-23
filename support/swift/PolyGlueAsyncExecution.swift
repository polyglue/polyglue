import polyglue

extension PolyGlueSupport {
    // Runs one async call of a Swift implementation in its own task, which the caller's cancellation cancels.
    package enum AsyncExecution {
        package typealias Fail = @Sendable (polyglue_token, polyglue_status) -> polyglue_status
        package typealias FailDetails = @Sendable (polyglue_token, Swift.OpaquePointer?) -> polyglue_status

        package static func start(_ completion: polyglue_token, _ execution: polyglue_token, operation: Swift.String, fail: @escaping Fail, failDetails: @escaping FailDetails, _ work: @escaping @Sendable () async throws -> Swift.Void) {
            let task = Swift.Task {
                defer {
                    _ = polyglue_async_execution_end(execution, nil)
                    _ = polyglue_async_execution_release(execution, nil)
                    _ = polyglue_async_completion_release(completion, nil)
                }

                var cancelled: Swift.UInt8 = 0
                let status = polyglue_async_execution_cancelled(execution, &cancelled, nil)

                guard status == POLYGLUE_OK && cancelled == 0 else {
                    _ = fail(completion, status == POLYGLUE_OK ? POLYGLUE_CANCELLED : status)
                    return
                }

                do {
                    try await work()
                } catch {
                    reject(completion, error, operation: operation, fail: fail, failDetails: failDetails)
                }
            }

            PolyGlueSupport.StopSignal.arm(execution, stop: { task.cancel() }) { polyglue_async_execution_watch($0, $1, nil) }
        }

        // The caller receives the operation, phase and message of a failure. Without memory for them the operation still fails with its status.
        private static func reject(_ completion: polyglue_token, _ error: any Swift.Error, operation: Swift.String, fail: Fail, failDetails: FailDetails) {
            let failure = error as? PolyGlueRuntimeError

            if error is Swift.CancellationError || failure?.status == .cancelled {
                _ = fail(completion, POLYGLUE_CANCELLED)
                return
            }

            var details: Swift.OpaquePointer?
            let status = PolyGlueSupport.ErrorDetails.fail(&details, operation: operation, error: failure.map { outcome($0, operation: operation) } ?? error)

            guard let details else {
                _ = fail(completion, status)
                return
            }

            _ = failDetails(completion, details)
        }

        // These statuses describe a wait and never the outcome of an operation, so the runtime refuses them and the provider failed instead.
        private static func outcome(_ failure: PolyGlueRuntimeError, operation: Swift.String) -> any Swift.Error {
            guard failure.status == .drainPending || failure.status == .notReady else {
                return failure
            }

            return PolyGlueRuntimeError(.providerFailed, details: failure.details ?? PolyGlueErrorDetails(operation: operation, phase: "provider", message: failure.description))
        }
    }
}
