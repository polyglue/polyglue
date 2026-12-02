package polyglue.support

/**
 * Owns the right to request cancellation for the operations that observe its tokens.
 *
 * Cancelling is sticky and one-way. The collector releases the source once nothing refers to it, and [release] releases it at once. Releasing never cancels, and its tokens keep observing after it is released.
 */
public class CancellationSource {
    private val handle = PolyGlueHandle.acquire(::nativeRelease) { source -> nativeCreate(ServiceRegistry.context.token, source) }

    /** A new token that observes this source. The collector releases it once nothing refers to it. */
    public fun token(): CancellationToken {
        val source = handle.borrow()
        return CancellationToken.owning { token -> nativeToken(source, token) }
    }

    /** Requests cancellation once. Later calls change nothing. */
    public fun cancel() {
        PolyGlueRuntimeError.check(nativeRequest(handle.borrow()))
    }

    /** Releases the source at once without cancelling. A second call does nothing, and a later use fails with a stale handle. */
    public fun release() {
        handle.release()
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
