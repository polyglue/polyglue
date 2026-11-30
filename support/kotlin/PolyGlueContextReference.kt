package polyglue.support

/** Keeps a context reachable for an object that calls into it, such as a service reference obtained from a registry. */
internal class PolyGlueContextReference(token: LongArray) : AutoCloseable {
    private var reference: LongArray? = token

    val context: PolyGlueContext = PolyGlueContext.borrowingNative(token)

    override fun close() {
        val released = synchronized(this) {
            val previous = reference
            reference = null
            previous
        } ?: return

        PolyGlueRuntimeError.check(nativeRelease(released))
    }

    private companion object {
        @JvmStatic
        private external fun nativeRelease(reference: LongArray): Int
    }
}
