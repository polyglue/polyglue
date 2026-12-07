import AsyncExample
import Dispatch
import Foundation

@main
enum AsyncCheck {
    static func main() async throws {
        try await verifySensor()
        try await verifyMessages()
        print("Swift async C++ consumer passed")
    }

    private static func verifySensor() async throws {
        try OperationsFixture.setSensor()
        let sensor = try ServiceRegistry.get(Sensor.self)

        let reading = try await sensor.calibrate(reading: Reading(sensor: UInt64.max, value: -5), offset: 19)
        precondition(reading.sensor == UInt64.max && reading.value == 14)
        let count = try sensor.count()
        precondition(count == 7)
        try await sensor.reset()
        try ServiceRegistry.clear(Sensor.self)

        do {
            try await sensor.reset()
            preconditionFailure("Expected an empty sensor slot")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .missingService)
        }
    }

    private static func verifyMessages() async throws {
        try OperationsFixture.setMessages()
        let service = try ServiceRegistry.get(Messages.self)

        let text = "line\0é🙂"
        let bytes = Data([0, 1, 255])
        let message = Message(text: MessageText(value: text), data: bytes)
        let inline = try await service.text(input: text)
        precondition(inline == text)

        do {
            _ = try await service.text(input: "reject")
            preconditionFailure("Expected native failure")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed)
            precondition(error.details?.message == "The message was rejected")
        }

        let deferred = Task { try await service.echo(input: message) }
        try await waitForEcho()
        try await finishFromWorker()
        let output = try await deferred.value
        precondition(output.text.value == text && output.data == bytes)

        let cancelled = Task { try await service.echo(input: message) }
        try await waitForEcho()
        cancelled.cancel()
        do {
            _ = try await cancelled.value
            preconditionFailure("Expected task cancellation")
        } catch is CancellationError {
            do {
                try await finishFromWorker()
                preconditionFailure("Expected the late completion to be cancelled")
            } catch let error as PolyGlueRuntimeError {
                precondition(error.status == .cancelled)
            }
        }

        let beforeEntry = Task {
            while !Task.isCancelled {
                await Task.yield()
            }
            return try await service.echo(input: message)
        }
        beforeEntry.cancel()
        do {
            _ = try await beforeEntry.value
            preconditionFailure("Expected cancellation before entry")
        } catch is CancellationError {
            let pending = try OperationsFixture.echoPending()
            precondition(!pending)
        }
    }

    private static func waitForEcho() async throws {
        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(5)

        while try !OperationsFixture.echoPending() {
            guard clock.now < deadline else {
                throw PolyGlueRuntimeError(.notReady)
            }
            try await clock.sleep(for: .milliseconds(1))
        }
    }

    private static func finishFromWorker() async throws {
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, any Error>) in
            DispatchQueue.global().async {
                continuation.resume(with: Result { try OperationsFixture.finishEcho() })
            }
        }
    }
}
