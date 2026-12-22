package conformance.pairs.kotlin

import conformance.pairs.JavaHost

/** Runs every ordered pair of C, C++, Java and Kotlin in one JVM and writes the passed cases to the file named by the argument. */
public fun main(arguments: Array<String>) {
    Roster.joinNative()
    JavaHost.join()
    Roster.join("kotlin", KotlinPartner())
    Roster.joinStamps("kotlin", KotlinStampPartner())
    Roster.joinModels("kotlin", KotlinModelPartner())
    Roster.joinObjects("kotlin", KotlinObjectPartner())
    Roster.joinFlows("kotlin", KotlinFlowPartner())
    Roster.joinBuffers("kotlin", KotlinBufferPartner())
    Roster.joinSlots("kotlin", KotlinSlotPartner())
    Roster.joinTravels("kotlin", KotlinTravelPartner())
    val hosts = listOf("c", "cpp", "java", "kotlin")

    for (provider in hosts) {
        Roster.verifyNative(provider)

        if (provider != "java") {
            JavaHost.verify(provider)
        }

        if (provider != "kotlin") {
            KotlinConsumer(Roster.find(provider), provider).verify()
            KotlinStampConsumer(Roster.findStamps(provider), provider).verify()
            KotlinModelConsumer(Roster.findModels(provider), provider).verify()
            KotlinObjectConsumer(Roster.findObjects(provider), provider).verify()
            KotlinFlowConsumer(Roster.findFlows(provider), provider).verify()
            KotlinBufferConsumer(Roster.findBuffers(provider), provider).verify()
            KotlinSlotConsumer(Roster.findSlots(provider), provider).verify()
            KotlinTravelConsumer(Roster.findTravels(provider), provider).verify()
        }
    }

    DetachCheck(hosts).verify()
    Roster.save(arguments.single())
    println("Ordered pairs of ${hosts.joinToString()} passed")
}
