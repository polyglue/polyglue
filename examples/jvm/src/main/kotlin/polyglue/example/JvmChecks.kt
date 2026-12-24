package polyglue.example

import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

// Runs the shared Kotlin checks on a desktop JVM, where the C++ fixtures compile into one app binary that the support loads on the first call.
fun main() {
    try {
        GreetingsChecks.verify()
        ShelterChecks.verify()
        CameraChecks.verify()
        PairedChecks.verify()
        verifyClose()
        ClosedCallerChecks.verify()
    } finally {
        ServiceRegistry.drainDeferredReleases()
    }

    println("JVM direct calls, inheritance, generics, cancellation and streams passed")
    println("Java and Kotlin bindings of one module share their models passed")
}

// Closing the JVM finishes when native code and the collector dropped every Kotlin and Java object the checks bound.
private fun verifyClose() {
    val deadline = System.nanoTime() + 30_000_000_000L

    while (!closed()) {
        check(System.nanoTime() < deadline) { "Closing the JVM drains every object native code held" }
        System.gc()
    }

    ServiceRegistry.close(0)
}

private fun closed(): Boolean = try {
    ServiceRegistry.close(100)
    true
} catch (failure: PolyGlueRuntimeError) {
    check(failure.status == PolyGlueStatus.DrainPending)
    false
}
