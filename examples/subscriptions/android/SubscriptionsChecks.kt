package polyglue.example

import polyglue.example.subscriptions.Neighbor
import polyglue.example.subscriptions.NewsFeed
import polyglue.example.subscriptions.Reader
import polyglue.example.subscriptions.Subscription

internal class KotlinReader : Reader {
    val topics = mutableListOf<String>()

    override fun read(topic: String) {
        topics.add(topic)
    }
}

// The neighbor reads the subscription it borrows from C++ and gives it back unchanged.
internal class KotlinNeighbor : Neighbor {
    override fun borrow(subscription: Subscription): Subscription {
        subscription.reader.read("borrowed")
        return subscription
    }
}

internal object SubscriptionsChecks {
    // Kotlin passes its reader inside a record and an optional, and gets readers back from C++.
    fun verify() {
        val feed = NewsFeed.create()
        val reader = KotlinReader()
        val fallback = KotlinReader()
        check(feed.subscribe(Subscription("news", reader), fallback) == 2)
        check(feed.publish("weather") == 2)
        check(reader.topics == listOf("weather") && fallback.topics == listOf("weather"))

        val latest = checkNotNull(feed.latest())
        latest.read("direct")
        check(fallback.topics == listOf("weather", "direct"))

        val returned = feed.lend(KotlinNeighbor(), "comics")
        check(returned.topic == "comics")
        returned.reader.read("again")

        check(NewsFeed.create().latest() == null)
    }
}
