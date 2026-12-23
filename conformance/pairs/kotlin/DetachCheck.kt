package conformance.pairs.kotlin

import conformance.pairs.JavaHost
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

/** Detaches every host in turn while its clerk is in the slot. It runs last, because Java and Kotlin leave the process runtime together. */
internal class DetachCheck(private val hosts: List<String>) {
    fun verify() {
        hosts.filter { it != "c" && it != "cpp" }.forEach(Roster::leave)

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
        else -> Roster.attach(provider)
    }

    // The collector releases the references that Java and Kotlin hold to the objects of a host, so the detach waits for it.
    private fun detach(provider: String) {
        repeat(100) {
            System.gc()

            if (if (provider == "java" || provider == "kotlin") closeJvm() else Roster.detach(provider)) {
                return
            }
        }

        error("Another host still holds an object of $provider")
    }

    private fun closeJvm(): Boolean {
        try {
            ServiceRegistry.close(100)
        } catch (error: PolyGlueRuntimeError) {
            check(error.status == PolyGlueStatus.DrainPending) { "The JVM could not detach: ${error.status}" }
            return false
        }

        return true
    }
}
