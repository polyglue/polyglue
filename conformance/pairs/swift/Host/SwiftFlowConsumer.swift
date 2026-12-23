import Pairs

/// Awaits the operations and reads the streams of a partner from Swift and records each passed case.
struct SwiftFlowConsumer {
    let partner: any FlowPartner
    let recorder: SwiftRecorder

    func verify() async throws {
        try await verifyCategories()
        try await verifyThread()
        try await verifyCompletion()
        try await verifyCancellation()
        try await verifyEnds()
        try await verifyDemand()
    }

    private func verifyCategories() async throws {
        let rules = SwiftModelPartner()
        let names = ["a", "b"]
        let page = BuyerPage(items: [Buyer(name: "a", level: .low)], next: 41)
        let count = try await partner.answerCount(value: 5)
        let reversed = try await partner.answerNames(value: names)
        let next = try await partner.answerPage(value: page)
        let values = count == 6 && reversed == rules.nextNames(value: names) && next == rules.nextPage(value: page)
        let found = try await partner.answerNote(value: nil)
        let missing = try await partner.answerNote(value: "found")
        let outcome = try await partner.answerOutcome(value: .success("fine"))
        let wrapped = found == "found" && missing == nil && outcome == rules.nextOutcome(value: .success("fine"))
        let counter = try await partner.answerCounter(label: "late")
        let step = try await partner.answerStep(amount: 30)
        let references = try counter.add(amount: 6) == 6 && step(3) == 33
        try await partner.answerNothing()
        try requireAsync(values && wrapped && references, "every-return-category")
    }

    private func verifyThread() async throws {
        let caller = SwiftThread.current
        let thread = SwiftThread()
        let step: @Sendable (Int32) throws -> Int32 = { value in
            thread.record()
            return value + 10
        }
        let answer = try await partner.callFromThread(step: step, value: 8)
        try recorder.require(answer == 18 && thread.recorded != 0 && thread.recorded != caller, "callbacks.callback.thread-affinity", "callback-and-stream")
    }

    private func verifyCompletion() async throws {
        try requireAsync(try await partner.answerAtOnce(value: 7) == 7, "inline-completion")
        let answers = SwiftCounter(label: "answers", start: 0)
        let delayed = Task {
            let answer = try await partner.answerWhenOpen(value: 8)
            return answers.add(amount: answer)
        }
        try await Task.sleep(for: .milliseconds(20))
        let early = answers.total != 0
        try partner.open()
        try requireAsync(try await delayed.value == 8 && !early, "delayed-completion")
        try requireAsync(try await SwiftRecorder.failure { _ = try await partner.fail() } == .providerFailed, "error")
    }

    // Cancelling the task ends the call for its caller, and the token ends the work of the provider.
    private func verifyCancellation() async throws {
        let first = try PolyGlueCancellationSource()
        let call = Task { try await partner.runEndlessly(token: first.token) }
        let started = try await SwiftRecorder.becomes(partner.isRunning)
        call.cancel()
        let cancelled = await isCancelled(call)
        first.cancel()
        let ended = try await SwiftRecorder.becomes { try !partner.isRunning() }
        let second = try PolyGlueCancellationSource()
        let endless = Task { try await partner.runEndlessly(token: second.token) }
        let restarted = try await SwiftRecorder.becomes(partner.isRunning)
        second.cancel()
        let stopped = await isCancelled(endless)
        let idle = try await SwiftRecorder.becomes { try !partner.isRunning() }
        try requireAsync(started && cancelled && ended && restarted && stopped && idle, "cancellation")
    }

    private func verifyEnds() async throws {
        var numbers: [Int32] = []

        for try await number in try partner.streamNumbers(count: 100) {
            numbers.append(number)
        }

        try requireStream(numbers == Array(0..<100), "ordering")
        var items: [Int32] = []
        let status = try await SwiftRecorder.failure {
            for try await item in try partner.streamAndFail() {
                items.append(item)
            }
        }
        try requireStream(items == Array([0, 1].prefix(items.count)) && status == .providerFailed, "terminal-state")
    }

    // The loop asks for one number at a time, so the partner can be at most two numbers ahead of a slow reader.
    private func verifyDemand() async throws {
        var items: [Int32] = []
        var close = true
        var streamed = false

        for try await item in try partner.streamEndlessly() {
            items.append(item)
            try await Task.sleep(for: .milliseconds(30))
            close = try close && partner.producedCount() <= Int32(items.count) + 2
            streamed = try partner.isStreaming()

            if items.count == 6 {
                break
            }
        }

        try requireStream(close, "backpressure")
        try requireStream(items == Array(0..<6), "slow-consumer")
        try requireStream(try await SwiftRecorder.becomes { try !partner.isStreaming() } && streamed, "cancellation")
    }

    private func isCancelled(_ call: Task<Int32, any Error>) async -> Bool {
        do {
            _ = try await call.value
        } catch {
            return error is CancellationError
        }

        return false
    }

    private func requireAsync(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "async.async.\(name)", "async")
    }

    private func requireStream(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "streams.stream.\(name)", "callback-and-stream")
    }
}
