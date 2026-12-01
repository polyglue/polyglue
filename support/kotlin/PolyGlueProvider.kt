package polyglue.support

internal class PolyGlueProvider private constructor(private var owner: LongArray?) : AutoCloseable {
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

    internal companion object {
        internal fun acquire(attach: (LongArray) -> Int): PolyGlueProvider {
            val token = LongArray(4)
            val provider = PolyGlueProvider(token)
            PolyGlueRuntimeError.check(attach(token))
            return provider
        }

        @JvmStatic
        private external fun nativeRelease(owner: LongArray): Int
    }
}
