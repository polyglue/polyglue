import AsyncBindings
import AsyncFixture
import Dispatch
import Foundation
import PolyGlueNativeABI

@main
enum AsyncCheck {
    static func main() async throws {
        var context = pg_token()
        try check(pg_context_open(&context))
        let control = context
        defer { precondition(pg_context_release(control) == PG_OK) }

        try await verifySensor(in: control)
        try await verifyMessages(in: control)
        try await closeContext(control)
        print("Swift async C++ consumer passed")
    }

    private static func verifySensor(in context: pg_token) async throws {
        var token = pg_token()
        try check(pg_async_fixture_bind_sensor(context, &token))
        let owner = try PolyGlueProvider(retaining: token)
        try check(pg_provider_release(token))

        var alternate = pg_token()
        try check(pg_context_open(&alternate))
        defer { precondition(pg_context_release(alternate) == PG_OK) }
        do {
            _ = try connect(Sensor.self, using: owner, in: alternate)
            preconditionFailure("Expected invalid origin")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == PG_INVALID_ORIGIN)
        }
        try check(pg_context_close(alternate))

        let sensor = try connect(Sensor.self, using: owner, in: context)
        try owner.close()

        let reading = try await sensor.calibrate(reading: Reading(sensor: UInt64.max, value: -5), offset: 19)
        precondition(reading.sensor == UInt64.max && reading.value == 14)
        let count = try sensor.count()
        precondition(count == 7)
        try await sensor.reset()
    }

    private static func verifyMessages(in context: pg_token) async throws {
        var token = pg_token()
        try check(pg_async_fixture_bind_messages(context, &token))
        let owner = try PolyGlueProvider(retaining: token)
        try check(pg_provider_release(token))
        let service = try connect(Messages.self, using: owner, in: context)
        try owner.close()

        let text = "line\0é🙂"
        let bytes = Data([0, 1, 255])
        let message = Message(text: MessageText(value: text), data: bytes)
        let inline = try await service.text(input: text)
        precondition(inline == text)

        do {
            _ = try await service.text(input: "reject")
            preconditionFailure("Expected native failure")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == PG_PROVIDER_FAILED)
        }

        let deferred = Task { try await service.echo(input: message) }
        try await waitForEcho()
        try check(await finishFromWorker())
        let output = try await deferred.value
        precondition(output.text.value == text && output.data == bytes)

        let cancelled = Task { try await service.echo(input: message) }
        try await waitForEcho()
        cancelled.cancel()
        do {
            _ = try await cancelled.value
            preconditionFailure("Expected task cancellation")
        } catch is CancellationError {
            let late = await finishFromWorker()
            precondition(late == PG_CANCELLED)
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
            precondition(pg_async_fixture_echo_pending() == 0)
        }
    }

    private static func waitForEcho() async throws {
        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(5)

        while pg_async_fixture_echo_pending() == 0 {
            guard clock.now < deadline else {
                throw PolyGlueRuntimeError(status: PG_NOT_READY)
            }
            try await clock.sleep(for: .milliseconds(1))
        }
    }

    private static func finishFromWorker() async -> pg_status {
        await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: pg_async_fixture_finish_echo())
            }
        }
    }

    private static func closeContext(_ context: pg_token) async throws {
        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(5)

        while clock.now < deadline {
            let status = pg_context_close(context)
            if status != PG_DRAIN_PENDING {
                return try check(status)
            }
            try await clock.sleep(for: .milliseconds(1))
        }

        throw PolyGlueRuntimeError(status: PG_DRAIN_PENDING)
    }

    private static func check(_ status: pg_status) throws {
        guard status == PG_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
