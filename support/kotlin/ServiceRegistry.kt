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

    /** The attachment of the JVM, which generated code binds every implementation in. */
    internal val host: PolyGlueContext
        get() = polyglue.support.ServiceRegistry.host()

    internal fun setProvider(bind: (PolyGlueContext) -> PolyGlueProvider, publish: (LongArray) -> Int) {
        polyglue.support.ServiceRegistry.setProvider(bind, publish)
    }

    internal fun lookUp(publish: (LongArray) -> Int): PolyGlueProvider = polyglue.support.ServiceRegistry.lookUp(publish)

    internal fun query(read: (IntArray) -> Int): Boolean = polyglue.support.ServiceRegistry.query(read)

    /** Releases the Kotlin implementations whose last native reference was dropped on a thread without a JVM. Call it from a JVM thread. */
    public fun drainDeferredReleases() {
        polyglue.support.ServiceRegistry.drainDeferredReleases()
    }

    /**
     * Detaches Kotlin and Java from the process runtime: clears the services they set, ends their observations and waits until native code has released every Kotlin and Java object it holds. Services that other languages set keep working.
     *
     * It fails with DrainPending when native code still holds an object after the time limit. The JVM then stays closing, and another call goes on waiting. The references Kotlin and Java still hold fail with ClosedAttachment, and after a successful close the next use attaches the JVM again.
     */
    public fun close(timeoutMillis: Long) {
        polyglue.support.ServiceRegistry.close(timeoutMillis)
    }
}
