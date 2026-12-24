package conformance.pairs.kotlin

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry
import java.util.concurrent.atomic.AtomicInteger

/** Reaches the clerk of a partner through its slot from Kotlin and records each passed case. */
internal class KotlinSlotConsumer(private val partner: SlotPartner, private val provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify(): Unit = runBlocking {
        ServiceRegistry.clear(Clerk::class)
        val clerk = ServiceRegistry.get(Clerk::class)
        require(isEmpty(clerk), "missing-service")
        val signals = AtomicInteger()
        val watching = launch(Dispatchers.Default) { ServiceRegistry.observe(Clerk::class).collect { signals.incrementAndGet() } }
        val watched = signaled(signals, 0)
        partner.setClerk(1)
        val set = signaled(signals, 1)
        require(holds(clerk, 1), "set")
        partner.notifyClerk()
        val notified = signaled(signals, 2)
        partner.setClerk(2)
        require(holds(clerk, 2), "replace")
        watching.cancelAndJoin()
        val count = signals.get()
        partner.clearClerk()
        require(watched && set && notified && signals.get() == count, "observe")
        require(isEmpty(clerk), "clear")
    }

    /** Calls the clerk of a host before it detaches, and returns the check that finds the slot empty after that. */
    fun meet(): Runnable {
        val clerk = ServiceRegistry.get(Clerk::class)
        check(holds(clerk, 9)) { "The clerk of $provider is not in the slot" }
        // Java and Kotlin share one attachment, so once Java detaches, the clerk that Kotlin holds ends too.
        val expected = if (provider == "java") PolyGlueStatus.ClosedAttachment else PolyGlueStatus.MissingService
        return Runnable { require(isEmpty(clerk, expected), "host-detach") }
    }

    private fun isEmpty(clerk: Clerk, expected: PolyGlueStatus = PolyGlueStatus.MissingService): Boolean = !ServiceRegistry.contains(Clerk::class) && recorder.failure { clerk.name() } == expected

    private fun holds(clerk: Clerk, number: Int): Boolean = ServiceRegistry.contains(Clerk::class) && clerk.name() == "$provider:$number"

    // The first signal comes when the collection starts, and each later one after a change.
    private suspend fun signaled(signals: AtomicInteger, count: Int): Boolean {
        repeat(10_000) {
            if (signals.get() > count) {
                return true
            }

            delay(1)
        }

        return false
    }

    private fun require(condition: Boolean, name: String) = recorder.require(condition, "services.slot.$name", "input-output")
}
