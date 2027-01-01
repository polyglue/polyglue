package conformance.pairs.kotlin

import conformance.pairs.JavaHost
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

/** Java and Kotlin as two hosts in one JVM. The C++ host runs each action with the name of a host and reads whether it is done. */
public object JvmHost {
    private val misses = mutableMapOf<String, Runnable>()

    init {
        System.loadLibrary("pairs")
    }

    @JvmStatic
    public fun run(host: String, action: String, other: String): Boolean {
        val java = host == "java"

        when (action) {
            "join" -> if (java) JavaHost.join() else KotlinHost.join()
            "verify" -> if (java) JavaHost.verify(other) else KotlinHost.verify(other)
            "attach" -> if (java) JavaHost.attach() else KotlinHost.attach()
            // Before Android 15, System.gc() may only note the request, and the runtime call always collects.
            "collect" -> Runtime.getRuntime().gc()
            "detach" -> return detach()
            "meet" -> misses[host] = if (java) JavaHost.meet(other) else KotlinHost.meet(other)
            "miss" -> checkNotNull(misses.remove(host)) { "$host has not met the clerk of $other" }.run()
            else -> error("$host has no action $action")
        }

        return true
    }

    // Reports whether the JVM left the process runtime, which Java and Kotlin leave together. Another host can still hold one of its objects for a moment.
    private fun detach(): Boolean {
        try {
            ServiceRegistry.close(100)
        } catch (error: PolyGlueRuntimeError) {
            check(error.status == PolyGlueStatus.DrainPending) { "The JVM could not detach: ${error.status}" }
            return false
        }

        return true
    }
}
