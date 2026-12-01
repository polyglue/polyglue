package polyglue.support

/**
 * Owns the right to request cancellation for the operations that observe its tokens.
 *
 * Cancelling is sticky and one-way. Closing the source does not cancel, and its tokens keep observing after it closes.
 */
public class CancellationSource : AutoCloseable {
    private var handle: LongArray? = LongArray(4).also { token -> PolyGlueRuntimeError.check(nativeCreate(ServiceRegistry.context.token, token)) }

    /** A new token that observes this source. Close it when no operation needs it anymore. */
    public fun token(): CancellationToken {
        val token = LongArray(4)
        PolyGlueRuntimeError.check(nativeToken(borrow(), token))
        return CancellationToken(token, owning = true)
    }

    /** Requests cancellation once. Later calls change nothing. */
    public fun cancel() {
        PolyGlueRuntimeError.check(nativeRequest(borrow()))
    }

    override fun close() {
        val released = synchronized(this) {
            val previous = handle
            handle = null
            previous
        }

        if (released != null) {
            PolyGlueRuntimeError.check(nativeRelease(released))
        }
    }

    private fun borrow(): LongArray = synchronized(this) {
        handle ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
    }

    private companion object {
        @JvmStatic
        private external fun nativeCreate(context: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeToken(source: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeRequest(source: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(source: LongArray): Int
    }
}
