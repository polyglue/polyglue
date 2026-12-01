import TelemetryBindings

// Returns Swift sequences that C++ reads as streams.
final class SwiftFeed: Feed, Sendable {
    func numbers(count: Int32) throws -> PolyGlueStream<Int64> {
        PolyGlueStream(AsyncStream { continuation in
            for value in 1...Int64(count) {
                continuation.yield(value)
            }

            continuation.finish()
        })
    }

    func labels() throws -> PolyGlueStream<String> {
        PolyGlueStream(AsyncStream { continuation in
            for label in ["ä", "b", "", "c"] {
                continuation.yield(label)
            }

            continuation.finish()
        })
    }

    func failing() throws -> PolyGlueStream<Int64> {
        PolyGlueStream(AsyncThrowingStream { continuation in
            continuation.yield(1)
            continuation.finish(throwing: PolyGlueRuntimeError(.invalidState))
        })
    }
}

enum StreamsCheck {
    static func verify(_ condition: Bool, _ message: String) {
        guard condition else {
            fatalError(message)
        }
    }

    static func reading() async throws {
        let sensor = try Sensor.create()
        var received: [Reading] = []

        for try await reading in try sensor.readings(count: 5) {
            received.append(reading)
        }

        verify(received.map(\.sensor) == [0, 1, 2, 3, 4], "Swift reads every C++ item in order")
        verify(received[3].label == "sensor 3" && received[3].unit == .fahrenheit && received[3].value == 1.5, "Each item keeps its fields")

        let readings = try sensor.readings(count: 1)
        var iterator = readings.makeAsyncIterator()
        verify(try await iterator.next()?.sensor == 0, "A stream is read once")
        var second = readings.makeAsyncIterator()

        do {
            _ = try await second.next()
            verify(false, "A second iteration fails")
        } catch let error as PolyGlueRuntimeError {
            verify(error.status == .invalidState, "A second iteration fails with invalidState")
        }

        var units: [Unit] = []

        do {
            for try await unit in try sensor.broken() {
                units.append(unit)
            }

            verify(false, "A failed stream throws")
        } catch let error as PolyGlueRuntimeError {
            verify(error.status == .providerFailed && units.isEmpty, "A failed stream ends with its status")
        }
    }

    // Stopping a task that waits for the next tick cancels the subscription, and the C++ producer sees the cancellation.
    static func cancelling() async throws {
        let sensor = try Sensor.create()
        let ticks = try sensor.ticks()
        let reader = Task {
            var count = 0

            for try await _ in ticks {
                count += 1
            }

            return count
        }

        while try !sensor.tickerCancelled() {
            reader.cancel()
            await Task.yield()
        }

        switch await reader.result {
        case .success:
            verify(false, "An unbounded stream only ends when its reader cancels")
        case .failure(let error):
            verify(error is CancellationError, "A cancelled reader ends with CancellationError")
        }

        verify(try sensor.tickerCancelled(), "The C++ producer sees the cancellation")
    }

    static func feeding() throws {
        let sensor = try Sensor.create()
        verify(try sensor.total(feed: SwiftFeed()) == 15, "C++ reads a Swift sequence in order")
        verify(try sensor.joined(feed: SwiftFeed()) == "äbc", "C++ reads Swift strings, including an empty one")
        verify(try sensor.failure(feed: SwiftFeed()) == Int32(PolyGlueStatus.invalidState.rawValue), "A Swift sequence that throws ends the stream with its status")
    }
}

@main
struct Main {
    static func main() async throws {
        try await StreamsCheck.reading()
        try await StreamsCheck.cancelling()
        try StreamsCheck.feeding()
        print("Swift streams passed")
    }
}
