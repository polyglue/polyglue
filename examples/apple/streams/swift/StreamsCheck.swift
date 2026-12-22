import Foundation
import Synchronization
import Telemetry

// Returns Swift sequences that C++ reads as streams.
final class SwiftFeed: Feed, Sendable {
    // The sensor whose probes relay(count:) passes on. It must outlive the streams it produces.
    private let sensor: Sensor
    // The photos the last shots stream sent, which the checks write once C++ dropped every item.
    let streamed = Mutex<[PolyGlueData]>([])

    init(sensor: Sensor) {
        self.sensor = sensor
    }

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

    // Relays the probes C++ streams, so the same C++ objects cross back.
    func relay(count: Int32) throws -> PolyGlueStream<Probe> {
        PolyGlueStream(try sensor.probes(count: count))
    }

    func frames() throws -> PolyGlueStream<PolyGlueData> {
        let frames = try [Foundation.Data([1, 2]), Foundation.Data([3, 4, 5])].map { try PolyGlueData.copy($0) }

        return PolyGlueStream(AsyncStream { continuation in
            for frame in frames {
                continuation.yield(frame)
            }

            continuation.finish()
        })
    }

    func shots() throws -> PolyGlueStream<Shot> {
        let photos = try [Foundation.Data([1, 2]), Foundation.Data([3, 4, 5])].map { try PolyGlueData.copy($0) }
        streamed.withLock { $0 = photos }

        return PolyGlueStream(AsyncStream { continuation in
            for (index, photo) in photos.enumerated() {
                continuation.yield(Shot(label: "shot \(index)", photo: photo))
            }

            continuation.finish()
        })
    }

    func failing() throws -> PolyGlueStream<Int64> {
        PolyGlueStream(AsyncThrowingStream { continuation in
            continuation.yield(1)
            continuation.finish(throwing: PolyGlueRuntimeError(.invalidState, details: PolyGlueErrorDetails(operation: "", phase: "", message: "The feed failed")))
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

        var units: [Telemetry.Unit] = []

        do {
            for try await unit in try sensor.broken() {
                units.append(unit)
            }

            verify(false, "A failed stream throws")
        } catch let error as PolyGlueRuntimeError {
            verify(error.status == .providerFailed && error.description == "The sensor is gone" && units.isEmpty, "A failed stream ends with its status and its producer's message")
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

    // A stream nobody reads owns its source, so dropping it stops the C++ producer.
    static func dropping() async throws {
        let sensor = try Sensor.create()
        var unread: PolyGlueStream<Int64>? = try sensor.ticks()
        verify(try unread != nil && !sensor.tickerCancelled(), "The producer of an unread stream waits for demand")
        unread = nil

        for _ in 0..<1_000 where try !sensor.tickerCancelled() {
            try await Task.sleep(nanoseconds: 1_000_000)
        }

        verify(try sensor.tickerCancelled(), "Dropping an unread stream stops its producer")
    }

    // Streams carry references to C++ objects and shared buffers in both directions.
    static func references() async throws {
        let sensor = try Sensor.create()
        var names: [String] = []

        for try await probe in try sensor.probes(count: 3) {
            names.append(try probe.name())
        }

        var frames: [Foundation.Data] = []

        for try await frame in try sensor.frames(count: 3) {
            frames.append(try frame.bytes())
        }

        verify(names == ["probe 0", "probe 1", "probe 2"], "Swift reads C++ references from a stream")
        verify(frames == [Foundation.Data([0]), Foundation.Data([1, 1]), Foundation.Data([2, 2, 2])], "Swift reads shared buffers from a stream")
        verify(try sensor.relayed(feed: SwiftFeed(sensor: sensor)) == "probe 0,probe 1,probe 2", "C++ reads references a Swift sequence relays")
        verify(try sensor.sizes(feed: SwiftFeed(sensor: sensor)) == 5, "C++ reads buffers a Swift sequence produces")
        var shots: [Shot] = []

        for try await shot in try sensor.shots(count: 2) {
            shots.append(shot)
        }

        verify(try shots.count == 2 && shots[1].label == "print 1" && shots[1].photo.bytes() == Foundation.Data([1, 9]), "Swift reads DataRef values inside the stream items of a C++ stream")
        let feed = SwiftFeed(sensor: sensor)
        verify(try sensor.shotLabels(feed: feed) == "[shot 0:12][shot 1:345]", "C++ reads DataRef values inside the stream items of a Swift sequence")

        // A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
        for photo in feed.streamed.withLock({ $0 }) {
            try photo.withUnsafeMutableBytes { $0[0] = 7 }
        }

        verify(try feed.streamed.withLock({ $0 }).allSatisfy { try $0.bytes().first == 7 }, "The glue keeps no owner of a DataRef a Swift sequence sends inside a record")
        try ServiceRegistry.set(Pager.self, SwiftPager())
        verify(try sensor.awaited() == 1234, "C++ awaits the stream an async Swift operation returns")
        let pager = SwiftPager()
        verify(try sensor.paged(pager: pager, count: 3) == 123, "C++ awaits an async operation of a Swift pager passed as a reference")
        var forwarded: [Int64] = []

        for try await page in try await sensor.forward(pager: pager).pages(count: 2) {
            forwarded.append(page)
        }

        verify(forwarded == [1, 2], "A Swift pager returned by C++ still answers its async operations")
    }

    static func feeding() throws {
        let sensor = try Sensor.create()
        verify(try sensor.total(feed: SwiftFeed(sensor: sensor)) == 15, "C++ reads a Swift sequence in order")
        verify(try sensor.joined(feed: SwiftFeed(sensor: sensor)) == "äbc", "C++ reads Swift strings, including an empty one")
        verify(try sensor.failure(feed: SwiftFeed(sensor: sensor)) == Int32(PolyGlueStatus.invalidState.rawValue), "A Swift sequence that throws ends the stream with its status")
    }
}

// A Swift pager whose async operation returns its stream only after a suspension, so C++ awaits it and then reads 1 to count.
final class SwiftPager: Pager, Sendable {
    func pages(count: Int32) async throws -> PolyGlueStream<Int64> {
        await Task.yield()
        return PolyGlueStream(AsyncStream { continuation in
            for value in 1...Int64(count) {
                continuation.yield(value)
            }

            continuation.finish()
        })
    }
}

@main
struct Main {
    static func main() async throws {
        try await StreamsCheck.reading()
        try await StreamsCheck.cancelling()
        try await StreamsCheck.dropping()
        try StreamsCheck.feeding()
        try await StreamsCheck.references()
        print("Swift streams passed")
    }
}
