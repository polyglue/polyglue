package conformance.pairs.kotlin

import polyglue.support.kotlin.ServiceRegistry

/** The partner that Kotlin implements for the service slot of Clerk. */
internal class KotlinSlotPartner : SlotPartner {
    override fun setClerk(number: Int) {
        ServiceRegistry.set(Clerk::class, KotlinClerk(number))
    }

    override fun clearClerk() {
        ServiceRegistry.clear(Clerk::class)
    }

    override fun notifyClerk() {
        ServiceRegistry.notify(Clerk::class)
    }
}
