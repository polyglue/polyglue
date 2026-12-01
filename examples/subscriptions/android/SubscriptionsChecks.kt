package polyglue.example

import polyglue.example.subscriptions.Echo
import polyglue.example.subscriptions.Hub
import polyglue.example.subscriptions.Listener
import polyglue.example.subscriptions.Subscription

internal class KotlinListener : Listener {
    val topics = mutableListOf<String>()

    override fun heard(topic: String) {
        topics.add(topic)
    }
}

// The echo calls the C++ listener it receives and returns the subscription unchanged.
internal class KotlinEcho : Echo {
    override fun bounce(subscription: Subscription): Subscription {
        subscription.listener.heard("bounced")
        return subscription
    }
}

internal object SubscriptionsChecks {
    // Kotlin passes its listener inside a record and an optional, and reads listeners back from C++.
    fun verify() {
        Hub.create().use { hub ->
            val listener = KotlinListener()
            val fallback = KotlinListener()
            check(hub.subscribe(Subscription("news", listener), fallback) == 2)
            check(hub.publish("weather") == 2)
            check(listener.topics == listOf("weather") && fallback.topics == listOf("weather"))

            val latest = checkNotNull(hub.latest())
            latest.heard("direct")
            check(fallback.topics == listOf("weather", "direct"))

            val echoed = hub.echo(KotlinEcho(), "echo")
            check(echoed.topic == "echo")
            echoed.listener.heard("again")
        }

        Hub.create().use { hub -> check(hub.latest() == null) }
    }
}
