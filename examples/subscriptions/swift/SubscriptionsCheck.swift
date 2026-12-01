import SubscriptionsBindings
import Synchronization

final class SwiftListener: Listener, Sendable {
    let heardTopics = Mutex([String]())

    func heard(topic: String) throws {
        heardTopics.withLock { $0.append(topic) }
    }
}

// The echo calls the C++ listener it receives and returns the subscription unchanged.
final class SwiftEcho: Echo, Sendable {
    func bounce(subscription: Subscription) throws -> Subscription {
        try subscription.listener.heard(topic: "bounced")
        return subscription
    }
}

@main
struct SubscriptionsCheck {
    // Swift passes its listener inside a record and an optional, and reads listeners back from C++.
    static func main() throws {
        let hub = try Hub.create()
        let listener = SwiftListener()
        let fallback = SwiftListener()
        let subscribed = try hub.subscribe(subscription: Subscription(topic: "news", listener: listener), fallback: fallback)
        let published = try hub.publish(topic: "weather")
        precondition(subscribed == 2 && published == 2)
        precondition(listener.heardTopics.withLock { $0 } == ["weather"] && fallback.heardTopics.withLock { $0 } == ["weather"])

        guard let latest = try hub.latest() else {
            preconditionFailure("The hub returns its latest listener")
        }

        try latest.heard(topic: "direct")
        precondition(fallback.heardTopics.withLock { $0 } == ["weather", "direct"])
        let empty = try Hub.create().latest()
        precondition(empty == nil)

        let echoed = try hub.echo(echo: SwiftEcho(), topic: "echo")
        precondition(echoed.topic == "echo")
        try echoed.listener.heard(topic: "again")
        print("Swift nested references passed")
    }
}
