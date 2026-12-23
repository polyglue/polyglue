package polyglue.support;

import java.util.Arrays;

/** Owns one provider reference of the native runtime. The collector releases it once nothing refers to it, and release() releases it at once. */
public final class PolyGlueProvider {
    private long[] storedOwner;
    private final boolean storedOwning;

    // The cleaner watches the owner words rather than this object, because every native call receives them as an argument, which keeps them reachable until the call returns.
    private PolyGlueCleaner.Registration storedRegistration;

    private PolyGlueProvider(long[] owner, boolean owning) {
        storedOwner = owner;
        storedOwning = owning;
        storedRegistration = owning ? watch(owner) : null;
    }

    /** Releases the reference at once. A second release does nothing, and a later call fails with a stale handle. */
    public void release() {
        long[] released = take();

        if (released != null && storedOwning) {
            PolyGlueRuntimeError.check(nativeRelease(released));
        }
    }

    public synchronized long[] borrow() {
        if (storedOwner == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.StaleHandle);
        }

        return storedOwner;
    }

    /** Hands the owner token to native code, which releases it, so this object no longer owns it. */
    public long[] transfer() {
        long[] previous = take();

        if (previous == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.StaleHandle);
        }

        return previous;
    }

    /** Hands the owner token to native code inside a result, which the exchange releases when the rest of the result fails to encode. */
    public long[] transfer(PolyGlueExchange exchange) {
        long[] owner = transfer();
        exchange.track(owner, PolyGlueProvider::releaseToken);
        return owner;
    }

    private synchronized long[] take() {
        long[] previous = storedOwner;
        storedOwner = null;

        if (storedRegistration != null) {
            storedRegistration.unregister();
            storedRegistration = null;
        }

        return previous;
    }

    public static PolyGlueProvider acquire(NativeCall attach) {
        long[] token = new long[4];
        PolyGlueRuntimeError.check(attach.call(token));
        return new PolyGlueProvider(token, true);
    }

    /** Takes over an owner token that native code returned, such as the result of a call. */
    public static PolyGlueProvider adopt(long[] words, int offset) {
        return new PolyGlueProvider(Arrays.copyOfRange(words, offset, offset + 4), true);
    }

    /** Takes over an owner token inside a result, which the exchange held until now. */
    public static PolyGlueProvider adopt(long[] words, int offset, PolyGlueExchange exchange) {
        PolyGlueProvider adopted = adopt(words, offset);
        exchange.claim(words, offset);
        return adopted;
    }

    /** Borrows a lease that native code grants for one call. The runtime ends the lease, so releasing it releases nothing. */
    public static PolyGlueProvider lease(long[] words, int offset) {
        return new PolyGlueProvider(Arrays.copyOfRange(words, offset, offset + 4), false);
    }

    /** Retains an owner token that native code lends only for the current call. */
    public static PolyGlueProvider retain(long[] words, int offset) {
        long[] borrowed = Arrays.copyOfRange(words, offset, offset + 4);
        return acquire(owner -> nativeRetain(borrowed, owner));
    }

    static int releaseToken(long[] owner) {
        return nativeRelease(owner);
    }

    // The action releases a copy of the words, so the registration never keeps them reachable. Nothing can receive a failure once the collector releases a reference, so its status is not reported.
    private static PolyGlueCleaner.Registration watch(long[] owner) {
        long[] copy = owner.clone();
        return PolyGlueCleaner.register(owner, () -> nativeRelease(copy));
    }

    private static native int nativeRelease(long[] owner);

    private static native int nativeRetain(long[] borrowed, long[] retained);
}
