package polyglue.support

/**
 * Observes cooperative cancellation without the right to cancel.
 *
 * The collector releases a token Kotlin owns once nothing refers to it, and [release] releases it at once. A token Kotlin receives in an implementation is lent for that call. Call [retain] to keep observing after the call returns.
 */
public class CancellationToken private constructor(private val handle: PolyGlueHandle) {
    /** Whether the source requested cancellation. */
    public val isCancelled: Boolean
        get() {
            val requested = IntArray(1)
            PolyGlueRuntimeError.check(nativeRequested(borrow(), requested))
            return requested[0] != 0
        }

    /** A token that keeps observing the same source until it is released. */
    public fun retain(): CancellationToken {
        val borrowed = borrow()
        return owning { retained -> nativeRetain(borrowed, retained) }
    }

    /** Releases this token at once. It never cancels. A second call does nothing, and a later use fails with a stale handle. Releasing a lent token only ends its use in Kotlin. */
    public fun release() {
        handle.release()
    }

    internal fun borrow(): LongArray = handle.borrow()

    internal companion object {
        internal fun owning(create: (LongArray) -> Int): CancellationToken = CancellationToken(PolyGlueHandle.acquire(::nativeRelease, create))

        // Borrows a token that native code lends for one call. The caller keeps ownership, so the lease is never registered and releasing it releases nothing.
        internal fun lease(words: LongArray, offset: Int): CancellationToken = CancellationToken(PolyGlueHandle(words.copyOfRange(offset, offset + 4), null))

        @JvmStatic
        private external fun nativeRequested(token: LongArray, output: IntArray): Int

        @JvmStatic
        private external fun nativeRetain(token: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(token: LongArray): Int
    }
}
