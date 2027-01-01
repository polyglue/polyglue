package polyglue.support.kotlin

import kotlinx.coroutines.CoroutineScope
import polyglue.support.Services
import kotlin.reflect.KClass
import kotlin.reflect.cast

/** Every interface has one service slot in the process. Any language can set it, the last implementation set wins and every caller reaches it. */
public object ServiceRegistry {
    /** Sets the implementation that every language reaches. Its suspend functions run in the scope, which is the default dispatcher when none is given. */
    public fun <T : Any> set(type: KClass<T>, implementation: T, scope: CoroutineScope? = null): Unit = Services.set(type.java, implementation, scope)

    /** Gets the service, which reaches the current implementation at every call, so it can be obtained before any language sets one. */
    public fun <T : Any> get(type: KClass<T>): T = type.cast(Services.get(type.java))

    public fun clear(type: KClass<*>): Unit = Services.clear(type.java)

    public fun contains(type: KClass<*>): Boolean = Services.contains(type.java)

    /**
     * Detaches Kotlin and Java from the process: clears the services they set and waits until native code has released every Kotlin and Java object it holds. Services that other languages set keep working.
     *
     * It fails with DrainPending when native code still holds an object after the time limit. The JVM then stays closing, and another call goes on waiting. The references Kotlin and Java still hold fail with ClosedAttachment, and after a successful close the next use attaches the JVM again.
     */
    public fun close(timeoutMillis: Long): Unit = Services.close(timeoutMillis)
}
