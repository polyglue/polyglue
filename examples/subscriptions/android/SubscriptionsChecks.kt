package polyglue.example

import polyglue.example.subscriptions.BatteryMonitor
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
        verifyListeners()
    }

    // The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
    private fun verifyListeners() {
        val monitor = BatteryMonitor.create()
        val first = mutableListOf<Int>()
        val second = mutableListOf<Int>()
        monitor.setListener { level -> first.add(level) }
        check(monitor.report(10) == 1)
        monitor.setListener { level -> second.add(level) }
        check(monitor.report(20) == 1)
        check(first == listOf(10) && second == listOf(20))
        monitor.setListener(null)
        monitor.setListener(null)
        check(monitor.report(30) == 0)

        val alpha = mutableListOf<Int>()
        val beta = mutableListOf<Int>()
        val one = monitor.subscribe { level -> alpha.add(level) }
        val two = monitor.subscribe { level -> beta.add(level) }
        check(monitor.report(40) == 2)
        one.cancel()
        one.cancel()
        check(!one.active() && two.active())
        check(monitor.report(50) == 1)
        check(alpha == listOf(40) && beta == listOf(40, 50))

        monitor.close()
        check(!two.active())
        check(monitor.report(60) == 0)
        check(beta == listOf(40, 50))
    }
}
