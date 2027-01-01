package polyglue.example

import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.awaitAll
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import polyglue.example.subscriptions.BatteryMonitor
import polyglue.example.subscriptions.LevelAuditor
import polyglue.example.subscriptions.LevelCheck
import polyglue.example.subscriptions.LevelFeed
import polyglue.example.subscriptions.LevelListener
import polyglue.example.subscriptions.LevelMark
import polyglue.example.subscriptions.LevelMeter
import polyglue.example.subscriptions.LevelRule
import polyglue.example.subscriptions.LevelUnit
import polyglue.example.subscriptions.Neighbor
import polyglue.example.subscriptions.NewsFeed
import polyglue.example.subscriptions.Reader
import polyglue.example.subscriptions.Subscription
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.atomic.AtomicBoolean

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

// Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
internal class SlowListener(private val refuses: Boolean = false) : LevelListener {
    val levels = CopyOnWriteArrayList<Int>()
    val overlapped = AtomicBoolean(false)
    private val busy = AtomicBoolean(false)

    override suspend fun receive(level: Int) {
        if (busy.getAndSet(true)) overlapped.set(true)
        delay(2)
        levels.add(level)
        busy.set(false)
        check(!refuses) { "The listener is full" }
    }
}

// Finds a check right when it accepts the first level and refuses the second.
internal class LimitAuditor : LevelAuditor {
    override suspend fun audit(check: LevelCheck): Boolean = check(1) && !check(2)
}

// Only a compile-time constant can be a const val.
private const val LEVEL_LABEL = LevelUnit.PERCENT + LevelUnit.MILLI_VOLT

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
        runBlocking {
            deliverEveryLevel()
            measureInOrder()
            cancelTheMeasure()
            askEveryCheck()
        }
    }

    // The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
    private suspend fun deliverEveryLevel() {
        val feed = LevelFeed.create(8)
        val slot = SlowListener()
        val other = SlowListener()
        feed.setListener(slot)
        val subscription = feed.subscribe(other)

        val counts = coroutineScope { (1..3).map { level -> async { feed.publish(level) } }.awaitAll() }
        check(counts == listOf(2, 2, 2))
        check(slot.levels == listOf(1, 2, 3) && other.levels == listOf(1, 2, 3))
        check(!slot.overlapped.get() && !other.overlapped.get())

        val refusing = SlowListener(refuses = true)
        feed.setListener(refusing)
        val failure = runCatching { feed.publish(4) }.exceptionOrNull()
        check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.ProviderFailed)
        check(refusing.levels == listOf(4) && other.levels.last() == 4)

        feed.setListener(null)
        subscription.cancel()
        subscription.cancel()
        check(!subscription.active() && feed.publish(5) == 0)
        check(slot.levels.size == 3)
        feed.close()
    }

    // The meter asks a suspend function about the next level only after the answer to the one before it.
    private suspend fun measureInOrder() {
        val asked = CopyOnWriteArrayList<Int>()
        val busy = AtomicBoolean(false)
        val safe =
            LevelMeter.create().measure(5) { level ->
                check(!busy.getAndSet(true)) { "A check has one level at a time" }
                delay(2)
                asked.add(level)
                busy.set(false)
                level <= 3
            }
        check(safe == 3 && asked == listOf(1, 2, 3, 4, 5))

        val failure = runCatching { LevelMeter.create().measure(1) { error("The sensor is offline") } }.exceptionOrNull()
        check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.ProviderFailed)
    }

    // The meter waits for the function in a C++ task, so cancelling the caller also cancels the function, and no other level is checked.
    private suspend fun cancelTheMeasure() =
        coroutineScope {
            val asked = CopyOnWriteArrayList<Int>()
            val started = CompletableDeferred<Unit>()
            val cancelled = CompletableDeferred<Int>()
            val measuring =
                async {
                    LevelMeter.create().measure(5) { level ->
                        asked.add(level)
                        started.complete(Unit)

                        try {
                            awaitCancellation()
                        } finally {
                            cancelled.complete(level)
                        }
                    }
                }
            started.await()
            measuring.cancel()
            check(withTimeout(10_000) { cancelled.await() } == 1 && asked == listOf(1))
        }

    // Every place that holds a check asks it, and Kotlin asks the ones that C++ hands over.
    private suspend fun askEveryCheck() {
        check(LEVEL_LABEL == "%mV \"raw\"" && LevelMark.UNKNOWN == -1 && LevelMark.PERCENT == -100L && LevelMark.LOWEST == Long.MIN_VALUE)
        check(LevelMark.STEP == 0.1f && LevelMark.STRICT && LevelAuditor.FIRST_LEVEL == 1 && LevelMeter.LAST_LEVEL == 100)

        val meter = LevelMeter.create()
        val safe: LevelCheck = { true }
        val unsafe: LevelCheck = { false }
        meter.begin(1) { level ->
            delay(2)
            level == 1
        }
        check(meter.outcome())
        meter.keep(safe)
        check(meter.recheck(1))
        meter.keep(null)
        check(!meter.recheck(1))
        check(meter.annotate(7) { level, unit -> "$level$unit" } == "7%")

        val limit = meter.limit(2)
        check(limit(2) && !limit(3) && meter.measure(5, limit) == 2)
        check(meter.apply(LevelRule("backup", unsafe, safe)) && !meter.apply(LevelRule("strict", unsafe, null)))
        check(meter.tally(listOf(safe, unsafe, limit)) == 2)
        check(meter.inspect(LimitAuditor(), 1))
        check(
            meter.exchange { auditor, received ->
                val first = auditor.audit(received)
                val answer: LevelCheck = { level -> first && level == 2 }
                answer
            },
        )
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
