package polyglue.support

public class PolyGlueProvider private constructor(private var owner: LongArray?) : AutoCloseable {
    public fun retainNativeOwner(): LongArray {
        val retained = LongArray(4)
        PolyGlueRuntimeError.check(nativeRetain(borrow(), retained))
        return retained
    }

    override fun close() {
        val released = synchronized(this) {
            val previous = owner
            owner = null
            previous
        }

        if (released != null) {
            PolyGlueRuntimeError.check(nativeRelease(released))
        }
    }

    internal fun borrow(): LongArray = synchronized(this) {
        owner ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
    }

    public companion object {
        public fun retainingNative(token: LongArray): PolyGlueProvider {
            return acquire { output -> nativeRetain(token.copyOf(), output) }
        }

        public fun drainDeferredReleases() {
            PolyGlueRuntimeError.check(nativeDrain())
        }

        internal fun acquire(attach: (LongArray) -> Int): PolyGlueProvider {
            val token = LongArray(4)
            val provider = PolyGlueProvider(token)
            PolyGlueRuntimeError.check(attach(token))
            return provider
        }

        @JvmStatic
        private external fun nativeRetain(owner: LongArray, retained: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(owner: LongArray): Int

        @JvmStatic
        private external fun nativeDrain(): Int
    }
}
