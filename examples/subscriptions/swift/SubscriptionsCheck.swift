import PolyGlue
import Subscriptions
import Synchronization

final class SwiftReader: Reader, Sendable {
    let readTopics = Mutex([String]())

    func read(topic: String) throws {
        readTopics.withLock { $0.append(topic) }
    }
}

// The neighbor reads the subscription it borrows from C++ and gives it back unchanged.
final class SwiftNeighbor: Neighbor, Sendable {
    func borrow(subscription: Subscription) throws -> Subscription {
        try subscription.reader.read(topic: "borrowed")
        return subscription
    }
}

// Finds a check right when it accepts the first level and refuses the second.
final class LimitAuditor: LevelAuditor, Sendable {
    func audit(check: @escaping LevelCheck) async throws -> Bool {
        let first = try await check(1)
        let second = try await check(2)
        return first && !second
    }
}

@main
struct SubscriptionsCheck {
    // Swift passes its reader inside a record and an optional, and gets readers back from C++.
    static func main() async throws {
        let feed = try NewsFeed.create()
        let reader = SwiftReader()
        let fallback = SwiftReader()
        let subscribed = try feed.subscribe(subscription: Subscription(topic: "news", reader: reader), fallback: fallback)
        let published = try feed.publish(topic: "weather")
        precondition(subscribed == 2 && published == 2)
        precondition(reader.readTopics.withLock { $0 } == ["weather"] && fallback.readTopics.withLock { $0 } == ["weather"])

        guard let latest = try feed.latest() else {
            preconditionFailure("The feed returns its latest reader")
        }

        try latest.read(topic: "direct")
        precondition(fallback.readTopics.withLock { $0 } == ["weather", "direct"])
        let empty = try NewsFeed.create().latest()
        precondition(empty == nil)

        let returned = try feed.lend(neighbor: SwiftNeighbor(), topic: "comics")
        precondition(returned.topic == "comics")
        try returned.reader.read(topic: "again")
        try listenAndSubscribe()
        try await deliverEveryLevel()
        try await measureInOrder()
        try await cancelTheMeasure()
        try await askEveryCheck()
        print("Swift nested references passed")
    }

    // The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
    static func listenAndSubscribe() throws {
        let monitor = try BatteryMonitor.create()
        let first = LevelRecorder()
        let second = LevelRecorder()
        try monitor.setListener(listener: { first.record($0) })
        let toFirst = try monitor.report(level: 10)
        try monitor.setListener(listener: { second.record($0) })
        let toSecond = try monitor.report(level: 20)
        precondition(toFirst == 1 && toSecond == 1 && first.received == [10] && second.received == [20])
        try monitor.setListener(listener: nil)
        try monitor.setListener(listener: nil)
        let toNobody = try monitor.report(level: 30)
        precondition(toNobody == 0)

        let alpha = LevelRecorder()
        let beta = LevelRecorder()
        let one = try monitor.subscribe(listener: { alpha.record($0) })
        let two = try monitor.subscribe(listener: { beta.record($0) })
        let toBoth = try monitor.report(level: 40)
        try one.cancel()
        try one.cancel()
        let oneActive = try one.active()
        let twoActive = try two.active()
        let toBeta = try monitor.report(level: 50)
        precondition(toBoth == 2 && !oneActive && twoActive && toBeta == 1)
        precondition(alpha.received == [40] && beta.received == [40, 50])

        try monitor.close()
        let ended = try two.active()
        let afterClose = try monitor.report(level: 60)
        precondition(!ended && afterClose == 0 && beta.received == [40, 50])
    }

    // The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
    static func deliverEveryLevel() async throws {
        let feed = try LevelFeed.create(capacity: 8)
        let slot = SlowListener()
        let other = SlowListener()
        try await feed.setListener(listener: slot)
        let subscription = try await feed.subscribe(listener: other)

        async let first = feed.publish(level: 1)
        async let second = feed.publish(level: 2)
        async let third = feed.publish(level: 3)
        let counts = try await [first, second, third]
        precondition(counts == [2, 2, 2] && slot.levels.sorted() == [1, 2, 3] && other.levels == slot.levels)
        precondition(!slot.overlapped && !other.overlapped)

        let refusing = SlowListener(refuses: true)
        try await feed.setListener(listener: refusing)

        do {
            _ = try await feed.publish(level: 4)
            preconditionFailure("The publisher hears about a listener that failed")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed && refusing.levels == [4] && other.levels.last == 4)
        }

        try await feed.setListener(listener: nil)
        try await subscription.cancel()
        try await subscription.cancel()
        let active = try subscription.active()
        let nobody = try await feed.publish(level: 5)
        precondition(!active && nobody == 0 && slot.levels.count == 3)
        try await feed.close()
    }

    // The meter asks an async closure about the next level only after the answer to the one before it.
    static func measureInOrder() async throws {
        let listener = SlowListener()
        let safe = try await LevelMeter.create().measure(levels: 5) { level in
            try await listener.receive(level: level)
            return level <= 3
        }
        precondition(safe == 3 && listener.levels == [1, 2, 3, 4, 5] && !listener.overlapped)

        do {
            _ = try await LevelMeter.create().measure(levels: 1) { _ in throw PolyGlueRuntimeError(.providerFailed) }
            preconditionFailure("The caller hears about a check that failed")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed)
        }
    }

    // The meter waits for the closure in a C++ task, so cancelling the caller also cancels the closure, and no other level is checked.
    static func cancelTheMeasure() async throws {
        let meter = try LevelMeter.create()
        let asked = LevelRecorder()
        let cancelled = LevelRecorder()
        let measuring = Task {
            try await meter.measure(levels: 5) { level in
                asked.record(level)

                do {
                    try await Task.sleep(for: .seconds(60))
                } catch {
                    cancelled.record(level)
                    throw error
                }

                return true
            }
        }

        while asked.received.isEmpty {
            try await Task.sleep(for: .milliseconds(1))
        }

        measuring.cancel()

        if case .success = await measuring.result {
            preconditionFailure("A cancelled measure has no result")
        }

        while cancelled.received.isEmpty {
            try await Task.sleep(for: .milliseconds(1))
        }

        precondition(asked.received == [1] && cancelled.received == [1])
    }

    // Every place that holds a check asks it, and Swift asks the ones that C++ hands over.
    static func askEveryCheck() async throws {
        let meter = try LevelMeter.create()
        precondition(LevelUnit.percent == "%" && LevelUnit.milliVolt == "mV \"raw\"" && LevelMark.unknown == -1 && LevelMark.percent == -100)
        precondition(LevelMark.lowest == Int64.min && LevelMark.step == 0.1 && LevelMark.strict && LevelAuditorStatics.firstLevel == 1 && LevelMeter.lastLevel == 100)
        let safe: LevelCheck = { _ in true }
        let unsafe: LevelCheck = { _ in false }
        try meter.begin(level: 1) { level in
            try await Task.sleep(nanoseconds: 2_000_000)
            return level == 1
        }
        let outcome = try await meter.outcome()
        try meter.keep(check: safe)
        let kept = try await meter.recheck(level: 1)
        try meter.keep(check: nil)
        let dropped = try await meter.recheck(level: 1)
        precondition(outcome && kept && !dropped)
        let note = try await meter.annotate(level: 7) { level, unit in "\(level)\(unit)" }
        precondition(note == "7%")

        let limit = try meter.limit(level: 2)
        let within = try await limit(2)
        let above = try await limit(3)
        let measured = try await meter.measure(levels: 5, check: limit)
        precondition(within && !above && measured == 2)
        let backup = try await meter.apply(rule: LevelRule(name: "backup", check: unsafe, backup: safe))
        let strict = try await meter.apply(rule: LevelRule(name: "strict", check: unsafe, backup: nil))
        let tally = try await meter.tally(checks: [safe, unsafe, limit])
        let inspected = try await meter.inspect(auditor: LimitAuditor(), limit: 1)
        let exchanged = try await meter.exchange { auditor, check in
            let first = try await auditor.audit(check: check)
            return { level in first && level == 2 }
        }
        precondition(backup && !strict && tally == 2 && inspected && exchanged)
    }
}
