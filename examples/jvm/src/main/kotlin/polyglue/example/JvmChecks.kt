package polyglue.example

import polyglue.support.kotlin.ServiceRegistry

// Runs the shared Kotlin checks on a desktop JVM, where the C++ fixtures compile into one app binary that the support loads on the first call.
fun main() {
    try {
        GreetingsChecks.verify()
        ShelterChecks.verify()
        CameraChecks.verify()
        PairedChecks.verify()
    } finally {
        ServiceRegistry.drainDeferredReleases()
    }

    println("JVM direct calls, inheritance, generics, cancellation and streams passed")
    println("Java and Kotlin bindings of one module share their models passed")
}
