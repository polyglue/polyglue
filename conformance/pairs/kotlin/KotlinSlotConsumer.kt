package conformance.pairs.kotlin

import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

/** Reaches the clerk of a partner through its slot from Kotlin and records each passed case. */
internal class KotlinSlotConsumer(private val provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify(partner: SlotPartner) {
        ServiceRegistry.clear(Clerk::class)
        val clerk = ServiceRegistry.get(Clerk::class)
        require(isEmpty(clerk), "missing-service")
        partner.setClerk(1)
        require(holds(clerk, 1), "set")
        partner.setClerk(2)
        require(holds(clerk, 2), "replace")
        partner.clearClerk()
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

    private fun require(condition: Boolean, name: String) = recorder.require(condition, "services.slot.$name", "input-output")
}
