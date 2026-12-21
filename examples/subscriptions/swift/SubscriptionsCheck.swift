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

@main
struct SubscriptionsCheck {
    // Swift passes its reader inside a record and an optional, and gets readers back from C++.
    static func main() throws {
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
}
