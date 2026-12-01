package polyglue.support

/**
 * Observes cooperative cancellation without the right to cancel.
 *
 * A token Kotlin receives in an implementation is lent for that call. Call [retain] to keep observing after the call returns.
 */
public class CancellationToken internal constructor(private var handle: LongArray?, private val owning: Boolean) : AutoCloseable {
    /** Whether the source requested cancellation. */
    public val isCancelled: Boolean
        get() {
            val requested = IntArray(1)
            PolyGlueRuntimeError.check(nativeRequested(borrow(), requested))
            return requested[0] != 0
        }

    /** A token that keeps observing the same source until it is closed. */
    public fun retain(): CancellationToken {
        val retained = LongArray(4)
        PolyGlueRuntimeError.check(nativeRetain(borrow(), retained))
        return CancellationToken(retained, owning = true)
    }

    override fun close() {
        val released = synchronized(this) {
            val previous = handle
            handle = null
            previous
        }

        if (released != null && owning) {
            PolyGlueRuntimeError.check(nativeRelease(released))
        }
    }

    internal fun borrow(): LongArray = synchronized(this) {
        handle ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
    }

    internal companion object {
        // Borrows a token that native code lends for one call. The caller keeps ownership, so closing the lease releases nothing.
        internal fun lease(words: LongArray, offset: Int): CancellationToken = CancellationToken(words.copyOfRange(offset, offset + 4), owning = false)

        @JvmStatic
        private external fun nativeRequested(token: LongArray, output: IntArray): Int

        @JvmStatic
        private external fun nativeRetain(token: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(token: LongArray): Int
    }
}
