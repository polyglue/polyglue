package polyglue.support;

/**
 * Owns the right to request cancellation for the operations that observe its tokens.
 *
 * <p>Cancelling is sticky and one-way. The collector releases the source once nothing refers to it, and release() releases it at once. Releasing never cancels, and its tokens keep observing after it is released.
 */
public final class CancellationSource {
    private final PolyGlueHandle storedHandle = PolyGlueHandle.acquire(CancellationSource::nativeRelease, source -> nativeCreate(ServiceRegistry.context().token(), source));

    /** A new token that observes this source. The collector releases it once nothing refers to it. */
    public CancellationToken token() {
        long[] source = storedHandle.borrow();
        return CancellationToken.owning(token -> nativeToken(source, token));
    }

    /** Requests cancellation once. Later calls change nothing. */
    public void cancel() {
        PolyGlueRuntimeError.check(nativeRequest(storedHandle.borrow()));
    }

    /** Releases the source at once without cancelling. A second call does nothing, and a later use fails with a stale handle. */
    public void release() {
        storedHandle.release();
    }

    private static native int nativeCreate(long[] context, long[] output);

    private static native int nativeToken(long[] source, long[] output);

    private static native int nativeRequest(long[] source);

    private static native int nativeRelease(long[] source);
}
