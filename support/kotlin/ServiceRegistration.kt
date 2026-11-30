package polyglue.support

/** Keeps a registered service discoverable until it is unregistered or closed. */
public class ServiceRegistration internal constructor(private var token: LongArray?) : AutoCloseable {
    /** Removes the registration. Removing it again changes nothing. */
    public fun unregister() {
        PolyGlueRuntimeError.check(nativeUnregister(borrow()))
    }

    /** Removes the registration and releases this control. */
    override fun close() {
        val released = synchronized(this) {
            val previous = token
            token = null
            previous
        } ?: return

        PolyGlueRuntimeError.check(nativeRelease(released))
    }

    private fun borrow(): LongArray = synchronized(this) {
        token ?: throw PolyGlueRuntimeError(4)
    }

    private companion object {
        @JvmStatic
        private external fun nativeUnregister(registration: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(registration: LongArray): Int
    }
}
