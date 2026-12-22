package conformance.pairs.kotlin

import conformance.pairs.JavaHost
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

/** Detaches every host in turn while its clerk is in the slot. It runs last, because Java and Kotlin leave the process runtime together. */
internal class DetachCheck(private val hosts: List<String>) {
    private val native = setOf("c", "cpp")

    fun verify() {
        (hosts - native).forEach(Roster::leave)

        for (provider in hosts) {
            attach(provider)
            Roster.meetClerk(provider)
            val checks = mutableListOf<() -> Unit>()

            if (provider != "java") {
                val check = JavaHost.meet(provider)
                checks += { check.run() }
            }

            if (provider != "kotlin") {
                checks += KotlinSlotConsumer(Roster.findSlots("c"), provider).meet()
            }

            detach(provider)
            Roster.missClerk(provider)
            checks.forEach { it() }
        }
    }

    private fun attach(provider: String) = when (provider) {
        "java" -> JavaHost.attach()
        "kotlin" -> ServiceRegistry.set(Clerk::class, KotlinClerk(9))
        else -> Roster.attachNative(provider)
    }

    private fun detach(provider: String) = if (provider in native) Roster.detachNative(provider) else closeJvm()

    // The collector releases the references that Java and Kotlin hold to their own partners, so the close waits for it.
    private fun closeJvm() {
        repeat(100) {
            System.gc()

            try {
                ServiceRegistry.close(100)
                return
            } catch (error: PolyGlueRuntimeError) {
                check(error.status == PolyGlueStatus.DrainPending) { "The JVM could not detach: ${error.status}" }
            }
        }

        error("Native code still holds an object of the JVM")
    }
}
