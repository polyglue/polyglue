package conformance.pairs.kotlin

import polyglue.support.kotlin.ServiceRegistry

/** Kotlin as one host of the process. */
internal object KotlinHost {
    fun join() {
        Roster.join("kotlin", KotlinPartner())
        Roster.joinStamps("kotlin", KotlinStampPartner())
        Roster.joinModels("kotlin", KotlinModelPartner())
        Roster.joinObjects("kotlin", KotlinObjectPartner())
        Roster.joinFlows("kotlin", KotlinFlowPartner())
        Roster.joinBuffers("kotlin", KotlinBufferPartner())
        Roster.joinSlots("kotlin", KotlinSlotPartner())
        Roster.joinTravels("kotlin", KotlinTravelPartner())
    }

    fun verify(provider: String) {
        KotlinConsumer(Roster.find(provider), provider).verify()
        KotlinStampConsumer(Roster.findStamps(provider), provider).verify()
        KotlinModelConsumer(Roster.findModels(provider), provider).verify()
        KotlinObjectConsumer(Roster.findObjects(provider), provider).verify()
        KotlinFlowConsumer(Roster.findFlows(provider), provider).verify()
        KotlinBufferConsumer(Roster.findBuffers(provider), provider).verify()
        KotlinSlotConsumer(Roster.findSlots(provider), provider).verify()
        KotlinTravelConsumer(Roster.findTravels(provider), provider).verify()
    }

    /** Puts a clerk of Kotlin in its slot, in the attachment that Java and Kotlin share. */
    fun attach(): Unit = ServiceRegistry.set(Clerk::class, KotlinClerk(9))

    /** Calls the clerk of a host before it detaches, and returns the check that finds the slot empty after that. */
    fun meet(provider: String): Runnable = KotlinSlotConsumer(Roster.findSlots("c"), provider).meet()
}
