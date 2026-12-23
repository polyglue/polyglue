package polyglue.support;

import java.util.Arrays;

/**
 * Observes cooperative cancellation without the right to cancel.
 *
 * <p>The collector releases a token Java owns once nothing refers to it, and release() releases it at once. A token Java receives in an implementation is lent for that call. Call retain() to keep observing after the call returns. A Java implementation of an async operation owns the token it receives.
 */
public final class CancellationToken {
    private final PolyGlueHandle storedHandle;

    private CancellationToken(PolyGlueHandle handle) {
        storedHandle = handle;
    }

    /** Whether the source requested cancellation. */
    public boolean isCancelled() {
        int[] requested = new int[1];
        PolyGlueRuntimeError.check(nativeRequested(borrow(), requested));
        return requested[0] != 0;
    }

    /** A token that keeps observing the same source until it is released. */
    public CancellationToken retain() {
        long[] borrowed = borrow();
        return owning(retained -> nativeRetain(borrowed, retained));
    }

    /** Releases this token at once. It never cancels. A second call does nothing, and a later use fails with a stale handle. Releasing a lent token only ends its use in Java. */
    public void release() {
        storedHandle.release();
    }

    /** The words of the token, which a call passes to native code. */
    public long[] borrow() {
        return storedHandle.borrow();
    }

    static CancellationToken owning(NativeCall create) {
        return new CancellationToken(PolyGlueHandle.acquire(CancellationToken::nativeRelease, create));
    }

    /** Borrows a token that native code lends for one call. The caller keeps ownership, so releasing the lease releases nothing. */
    public static CancellationToken lease(long[] words, int offset) {
        return new CancellationToken(new PolyGlueHandle(Arrays.copyOfRange(words, offset, offset + 4), null));
    }

    private static native int nativeRequested(long[] token, int[] output);

    private static native int nativeRetain(long[] token, long[] output);

    private static native int nativeRelease(long[] token);
}
