import Foundation
import PolyGlue
import Synchronization
import Telemetry

// Returns Swift sequences that C++ reads as streams.
final class SwiftFeed: Feed, Sendable {
    // The sensor whose probes relay(count:) passes on. It must outlive the streams it produces.
    private let sensor: Sensor
    // The photos the last shots stream sent, which the checks write once C++ dropped every item.
    let streamed = Mutex<[PolyGlueData]>([])
    // Whether the sequence of waiting() saw its reader leave.
    let abandoned = Atomic(false)

    init(sensor: Sensor) {
        self.sensor = sensor
    }

    func numbers(count: Int32) throws -> AsyncThrowingStream<Int64, any Error> {
        AsyncThrowingStream { continuation in
            for value in 1...Int64(count) {
                continuation.yield(value)
            }

            continuation.finish()
        }
    }

    func labels() throws -> AsyncThrowingStream<String, any Error> {
        AsyncThrowingStream { continuation in
            for label in ["ä", "b", "", "c"] {
                continuation.yield(label)
            }

            continuation.finish()
        }
    }

    // Relays the probes C++ streams, so the same C++ objects cross back.
    func relay(count: Int32) throws -> AsyncThrowingStream<Probe, any Error> {
        try sensor.probes(count: count)
    }

    func frames() throws -> AsyncThrowingStream<PolyGlueData, any Error> {
        let frames = try [Foundation.Data([1, 2]), Foundation.Data([3, 4, 5])].map { try PolyGlueData.copy($0) }

        return AsyncThrowingStream { continuation in
            for frame in frames {
                continuation.yield(frame)
            }

            continuation.finish()
        }
    }

    func shots() throws -> AsyncThrowingStream<Shot, any Error> {
        let photos = try [Foundation.Data([1, 2]), Foundation.Data([3, 4, 5])].map { try PolyGlueData.copy($0) }
        streamed.withLock { $0 = photos }

        return AsyncThrowingStream { continuation in
            for (index, photo) in photos.enumerated() {
                continuation.yield(Shot(label: "shot \(index)", photo: photo))
            }

            continuation.finish()
        }
    }

    func waiting() throws -> AsyncThrowingStream<Int64, any Error> {
        AsyncThrowingStream { continuation in
            continuation.onTermination = { [weak self] _ in self?.abandoned.store(true, ordering: .releasing) }
            continuation.yield(7)
        }
    }

    func failing() throws -> AsyncThrowingStream<Int64, any Error> {
        AsyncThrowingStream { continuation in
            continuation.yield(1)
            continuation.finish(throwing: PolyGlueRuntimeError(.invalidState, details: PolyGlueErrorDetails(operation: "", phase: "", message: "The feed failed")))
        }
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
        verify(try await iterator.next()?.sensor == 0, "A stream gives its first item")
        var second = readings.makeAsyncIterator()
        verify(try await second.next() == nil, "A second iterator goes on where the first one stopped")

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

        // A Swift sequence ends for a cancelled task, either quietly between two items or with CancellationError while it waits for one.
        if case .failure(let error) = await reader.result {
            verify(error is CancellationError, "A cancelled reader fails only with CancellationError")
        }

        verify(try sensor.tickerCancelled(), "The C++ producer sees the cancellation")
    }

    // A reader that is cancelled while it waits for an item that never comes stops waiting.
    static func cancellingWhileWaiting() async throws {
        let sensor = try Sensor.create()
        let stopped = Atomic(false)
        let reader = Task {
            defer { stopped.store(true, ordering: .releasing) }

            for try await _ in try sensor.silent() {}
        }

        try await Task.sleep(for: .milliseconds(50))
        reader.cancel()
        try await waitUntil("A cancelled reader stops waiting") { stopped.load(ordering: .acquiring) }
    }

    // A C++ reader that leaves cancels the task of the Swift sequence it was reading.
    static func leaving() async throws {
        let sensor = try Sensor.create()
        let feed = SwiftFeed(sensor: sensor)
        verify(try sensor.abandon(feed: feed) == 7, "C++ reads one number of a sequence that waits")
        try await waitUntil("A Swift sequence stops when its C++ reader leaves") { feed.abandoned.load(ordering: .acquiring) }
    }

    static func waitUntil(_ message: String, _ condition: () -> Bool) async throws {
        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(10)

        while !condition() {
            verify(clock.now < deadline, message)
            try await clock.sleep(for: .milliseconds(5))
        }
    }

    // An async Swift implementation tells C++ why it failed, sees a cancellation of its caller and passes references, enums and weak references.
    static func paging() async throws {
        let sensor = try Sensor.create()
        let pager = SwiftPager()
        let refusal = "\(PolyGlueStatus.providerFailed.rawValue)|telemetry.Pager.pages|provider|The page -1 does not exist"
        verify(try sensor.refusal(pager: pager) == refusal, "C++ receives the operation, phase and message of an async Swift failure")
        let lent = try await sensor.lend(pager: pager)
        let endless = Task { try await lent.pages(count: 0) }
        try await waitUntil("The pager starts a page that never finishes") { pager.waiting.load(ordering: .acquiring) }
        endless.cancel()
        try await waitUntil("Cancelling a call cancels the task of its Swift implementation") { pager.interrupted.load(ordering: .acquiring) }
        verify(try await lent.tune(unit: .fahrenheit, scale: .linear, alerts: [.sound, .light]) == .logarithmic, "An async operation returns a Swift implementation, which reads two enums and flags")
        let probe = try await firstProbe(sensor)
        verify(try await lent.nearest(probe: PolyGlueWeakRef(probe)).lock()?.name() == "probe 0", "An async Swift operation returns a WeakRef")

        guard case .seen(let found) = try sensor.locate(finder: { _ in try PolyGlueWeakRef(probe) }, name: "probe 0") else {
            fatalError("A callback returns a WeakRef that C++ returns inside a variant")
        }

        verify(try found.lock()?.name() == "probe 0", "A WeakRef inside a variant locks while Swift holds the probe")
    }

    static func firstProbe(_ sensor: Sensor) async throws -> Probe {
        for try await probe in try sensor.probes(count: 1) {
            return probe
        }

        fatalError("The sensor streams one probe")
    }

    // A stream nobody reads owns its source, so dropping it stops the C++ producer.
    static func dropping() async throws {
        let sensor = try Sensor.create()
        var unread: AsyncThrowingStream<Int64, any Error>? = try sensor.ticks()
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

        verify(try feed.streamed.withLock({ $0 }).allSatisfy { try $0.bytes().first == 7 }, "The bridge keeps no owner of a DataRef a Swift sequence sends inside a record")
        try ServiceRegistry.set(Pager.self, SwiftPager())
        verify(try sensor.awaited() == 1234, "C++ awaits the stream an async Swift operation returns")
        let pager = SwiftPager()
        verify(try sensor.paged(pager: pager, count: 3) == 123, "C++ awaits an async operation of a Swift pager passed as a reference")
        var forwarded: [Int64] = []

        for try await page in try await sensor.forward(pager: pager).pages(count: 2) {
            forwarded.append(page)
        }

        verify(forwarded == [1, 2], "A Swift pager returned by C++ still answers its async operations")

        do {
            for try await _ in try await sensor.forward(pager: pager).pages(count: SwiftPager.closingPage) {}
            verify(false, "A stream whose sequence throws ends with a failure")
        } catch let error as PolyGlueRuntimeError {
            verify(error.status == .providerFailed && error.details?.operation == "telemetry.Archive.close" && error.details?.phase == "runtime" && error.details?.message == "The archive is still closing", "A failed stream keeps the operation, phase and message of a nested call")
        }

        // A negative size throws instead of stopping the app.
        for refused in [{ _ = try PolyGlueData.allocate(count: -1) }, { _ = try PolyGlueData.allocate(count: 2).slice(offset: -1, count: 1) }, { _ = try PolyGlueData.allocate(count: 2).slice(offset: 0, count: -1) }] {
            do {
                try refused()
                verify(false, "A negative size is refused")
            } catch let error as PolyGlueRuntimeError {
                verify(error.status == .invalidArgument, "A negative size is an invalid argument")
            }
        }
    }

    static func feeding() throws {
        let sensor = try Sensor.create()
        verify(try sensor.total(feed: SwiftFeed(sensor: sensor)) == 15, "C++ reads a Swift sequence in order")
        verify(try sensor.joined(feed: SwiftFeed(sensor: sensor)) == "äbc", "C++ reads Swift strings, including an empty one")
        verify(try sensor.failure(feed: SwiftFeed(sensor: sensor)) == Int32(PolyGlueStatus.invalidState.rawValue), "A Swift sequence that throws ends the stream with its status")
    }
}

struct MissingPage: Error, CustomStringConvertible {
    let number: Int32

    var description: String {
        "The page \(number) does not exist"
    }
}

// A Swift pager whose async operation returns its stream only after a suspension, so C++ awaits it and then reads 1 to count.
final class SwiftPager: Pager, Sendable {
    static let closingPage: Int32 = 99
    // Whether a page that never finishes started, and whether it saw the cancellation of its task.
    let waiting = Atomic(false)
    let interrupted = Atomic(false)

    func tune(unit: Telemetry.Unit, scale: Scale, alerts: Alerts) async throws -> Scale {
        unit == .fahrenheit && scale == .linear && alerts == [.sound, .light] ? .logarithmic : .linear
    }

    func nearest(probe: PolyGlueWeakRef<Probe>) async throws -> PolyGlueWeakRef<Probe> {
        probe
    }

    func pages(count: Int32) async throws -> AsyncThrowingStream<Int64, any Error> {
        if count < 0 {
            throw MissingPage(number: count)
        }

        if count == 0 {
            try await withTaskCancellationHandler {
                waiting.store(true, ordering: .releasing)
                try await Task.sleep(for: .seconds(60))
            } onCancel: {
                interrupted.store(true, ordering: .releasing)
            }
        }

        await Task.yield()

        // The page fails in a nested call whose status describes a wait, which no stream can end with.
        if count == SwiftPager.closingPage {
            let nested = PolyGlueErrorDetails(operation: "telemetry.Archive.close", phase: "runtime", message: "The archive is still closing")
            return AsyncThrowingStream { $0.finish(throwing: PolyGlueRuntimeError(.drainPending, details: nested)) }
        }

        return AsyncThrowingStream { continuation in
            for value in 1...Int64(count) {
                continuation.yield(value)
            }

            continuation.finish()
        }
    }
}

@main
struct Main {
    static func main() async throws {
        try await StreamsCheck.reading()
        try await StreamsCheck.cancelling()
        try await StreamsCheck.cancellingWhileWaiting()
        try await StreamsCheck.leaving()
        try await StreamsCheck.dropping()
        try await StreamsCheck.paging()
        try StreamsCheck.feeding()
        try await StreamsCheck.references()
        print("Swift streams passed")
    }
}
