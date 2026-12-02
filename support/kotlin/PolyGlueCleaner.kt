package polyglue.support

import java.lang.ref.PhantomReference
import java.lang.ref.ReferenceQueue
import java.util.concurrent.ConcurrentHashMap

/**
 * Releases a native reference once the collector finds its owner unreachable.
 *
 * java.lang.ref.Cleaner needs Android API 33, so the support keeps its own phantom references. One daemon thread, started by the first registration, waits on the reference queue and runs each release once. A native object whose last reference it drops is destroyed on that thread, as when any other thread drops it, and a Kotlin implementation that loses its last reference only drops its JNI global reference there.
 */
internal object PolyGlueCleaner {
    private val queue = ReferenceQueue<Any>()
    private val registrations: MutableSet<Registration> = ConcurrentHashMap.newKeySet()

    init {
        val worker = Thread(::drain, "PolyGlue cleaner")
        worker.isDaemon = true
        worker.start()
    }

    // The action must not reach the owner, or the owner would never become unreachable.
    internal fun register(owner: Any, action: () -> Unit): Registration {
        val registration = Registration(owner, queue, action)
        registrations.add(registration)
        return registration
    }

    private fun drain() {
        while (true) {
            val reference = queue.remove()

            if (reference is Registration && registrations.remove(reference)) {
                reference.action()
            }
        }
    }

    /** One registered owner. Removing it before the collector enqueues it means its action never runs. */
    internal class Registration(owner: Any, queue: ReferenceQueue<Any>, internal val action: () -> Unit) : PhantomReference<Any>(owner, queue) {
        internal fun unregister() {
            registrations.remove(this)
            clear()
        }
    }
}
