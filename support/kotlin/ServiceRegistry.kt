package polyglue.support.kotlin

import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider

/**
 * Every interface has one service slot in the process runtime. Any layer can set it, the last implementation set wins and every caller reaches it.
 *
 * The generated code adds `set`, `get`, `clear`, `contains`, `notify` and `observe` for each interface.
 */
public object ServiceRegistry {
    /** The process runtime is created by the first call that needs it and is never closed. */
    internal val context: PolyGlueContext
        get() = polyglue.support.ServiceRegistry.context()

    internal fun setProvider(bind: (PolyGlueContext) -> PolyGlueProvider, publish: (LongArray) -> Int) {
        polyglue.support.ServiceRegistry.setProvider(bind, publish)
    }

    internal fun lookUp(publish: (LongArray) -> Int): PolyGlueProvider = polyglue.support.ServiceRegistry.lookUp(publish)

    internal fun query(read: (IntArray) -> Int): Boolean = polyglue.support.ServiceRegistry.query(read)

    /** Releases the Kotlin implementations whose last native reference was dropped on a thread without a JVM. Call it from a JVM thread. */
    public fun drainDeferredReleases() {
        polyglue.support.ServiceRegistry.drainDeferredReleases()
    }
}
