package polyglue.example

import polyglue.support.ServiceRegistry

// Runs the shared Kotlin checks on a desktop JVM, where the C++ fixtures load as one JNI library.
fun main() {
    System.load(checkNotNull(System.getProperty("polyglue.fixture")) { "Set polyglue.fixture to the JNI library path" })

    try {
        GreetingsChecks.verify()
        ShelterChecks.verify()
        CameraChecks.verify()
    } finally {
        ServiceRegistry.drainDeferredReleases()
    }

    println("JVM direct calls, inheritance, generics, cancellation and streams passed")
}
