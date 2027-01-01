import Foundation
import Pairs
import Synchronization

/// The partner that Swift implements for async operations and streams.
final class SwiftFlowPartner: FlowPartner {
    private let models = SwiftModelPartner()
    private let gate = SwiftGate()
    private let running = Atomic(false)
    private let endless = Mutex<SwiftEndlessNumbers?>(nil)

    func answerCount(value: Int32) async throws -> Int32 {
        try await later { value + 1 }
    }

    func answerNames(value: [String]) async throws -> [String] {
        try await later { models.nextNames(value: value) }
    }

    func answerPage(value: BuyerPage) async throws -> BuyerPage {
        try await later { models.nextPage(value: value) }
    }

    func answerNote(value: String?) async throws -> String? {
        try await later { models.nextNote(value: value) }
    }

    func answerOutcome(value: Result<String, Level>) async throws -> Result<String, Level> {
        try await later { models.nextOutcome(value: value) }
    }

    func answerCounter(label: String) async throws -> any Counter & Sendable {
        try await later { SwiftCounter(label: label, start: 0) }
    }

    func answerStep(amount: Int32) async throws -> Step {
        let step: Step = { $0 + amount }
        return try await later { step }
    }

    func answerNothing() async throws {
        try await later {}
    }

    // A thread of its own calls the step, because the pool of Swift may choose the thread that started the operation.
    func callFromThread(step: @escaping Step, value: Int32) async throws -> Int32 {
        try await withCheckedThrowingContinuation { answer in
            Thread.detachNewThread {
                answer.resume(with: Result { try step(value) })
            }
        }
    }

    func answerAtOnce(value: Int32) async -> Int32 {
        value
    }

    func answerWhenOpen(value: Int32) async -> Int32 {
        await gate.wait()
        return value
    }

    func open() {
        gate.open()
    }

    func fail() async throws -> Int32 {
        try await later { throw SwiftPairError("The Swift partner fails") }
    }

    // The cancel of the caller also cancels this task, so the sleep throws and the work ends before stop.
    func runEndlessly() async throws -> Int32 {
        running.store(true, ordering: .sequentiallyConsistent)
        defer { stop() }

        while isRunning() {
            try await Task.sleep(for: .milliseconds(1))
        }

        return 0
    }

    func stop() {
        running.store(false, ordering: .sequentiallyConsistent)
    }

    func isRunning() -> Bool {
        running.load(ordering: .sequentiallyConsistent)
    }

    func streamNumbers(count: Int32) -> AsyncThrowingStream<Int32, any Error> {
        AsyncThrowingStream { numbers in
            for number in 0..<count {
                numbers.yield(number)
            }

            numbers.finish()
        }
    }

    func streamEndlessly() -> AsyncThrowingStream<Int32, any Error> {
        let numbers = SwiftEndlessNumbers()
        endless.withLock { $0 = numbers }
        return numbers.stream()
    }

    func isStreaming() -> Bool {
        endless.withLock { $0?.isStreaming ?? false }
    }

    func producedCount() -> Int32 {
        endless.withLock { $0?.producedCount ?? 0 }
    }

    func streamAndFail() -> AsyncThrowingStream<Int32, any Error> {
        AsyncThrowingStream { numbers in
            numbers.yield(0)
            numbers.yield(1)
            numbers.finish(throwing: SwiftPairError("The Swift partner fails"))
        }
    }

    private func later<Value>(_ work: () throws -> Value) async throws -> Value {
        try await Task.sleep(for: .milliseconds(1))
        return try work()
    }
}
