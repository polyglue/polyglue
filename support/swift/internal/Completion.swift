import polyglue

extension Bridge {
    /// The right to finish an async call that Swift implements.
    struct Completion: @unchecked Sendable {
        private let native: polyglue_completion

        init(_ native: polyglue_completion) {
            self.native = native
        }

        /// Runs the work in a task, which stops when the caller cancels.
        func run<Result: Codec>(_ result: Result.Type, _ work: @escaping @Sendable () async throws -> Result.Value) {
            let task = Task {
                defer { _ = polyglue_async_end(native, nil) }

                do {
                    try complete(result, try await work())
                } catch {
                    fail(error)
                }
            }

            Signal.arm({ task.cancel() }) { polyglue_async_on_cancel(native, $0, nil) }
        }

        private func complete<Result: Codec>(_ result: Result.Type, _ value: Result.Value) throws {
            try withMemory { memory in
                let view = try result.place(value, memory)

                if polyglue_async_complete(native, view, result.size, nil) == POLYGLUE_OK {
                    memory.accepted()
                }
            }
        }

        private func fail(_ error: any Error) {
            let (status, known) = Failure.describe(error)
            _ = withMemory { polyglue_async_fail(native, status, Text.write(known.message, $0), nil) }
        }
    }
}
