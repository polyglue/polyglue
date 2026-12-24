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

    /** Owns a token that goes on to native code, so the attachment of the JVM does not hold it. */
    public static PolyGlueProvider acquire(NativeCall create) {
        long[] token = new long[4];
        PolyGlueRuntimeError.check(create.call(token));
        return new PolyGlueProvider(token, true);
    }

    /** Owns a token that stays in the JVM, so it stops working when the JVM closes. */
    public static PolyGlueProvider keep(NativeCall create) {
        long[] token = new long[4];
        PolyGlueRuntimeError.check(create.call(token));
        return keep(token);
    }

    /** Another token of the same provider, which goes on to native code. */
    public PolyGlueProvider share() {
        long[] borrowed = borrow();
        return acquire(owner -> nativeRetain(borrowed, owner));
    }

    /** Takes over an owner token that native code returned, such as the result of a call. */
    public static PolyGlueProvider adopt(long[] words, int offset) {
        return keep(Arrays.copyOfRange(words, offset, offset + 4));
    }

    /** Takes over an owner token inside a result, which the exchange held until now. */
    public static PolyGlueProvider adopt(long[] words, int offset, PolyGlueExchange exchange) {
        exchange.claim(words, offset);
        return adopt(words, offset);
    }

    /** Borrows a lease that native code grants for one call. The runtime ends the lease, so releasing it releases nothing. */
    public static PolyGlueProvider lease(long[] words, int offset) {
        long[] lease = Arrays.copyOfRange(words, offset, offset + 4);
        PolyGlueRuntimeError.check(hold(lease));
        return new PolyGlueProvider(lease, false);
    }

    /** Retains an owner token that native code lends only for the current call. */
    public static PolyGlueProvider retain(long[] words, int offset) {
        long[] borrowed = Arrays.copyOfRange(words, offset, offset + 4);
        return keep(owner -> nativeRetain(borrowed, owner));
    }

    private static PolyGlueProvider keep(long[] owner) {
        int status = hold(owner);

        if (status != PolyGlueStatus.Ok.getCode()) {
            nativeRelease(owner);
        }

        PolyGlueRuntimeError.check(status);
        return new PolyGlueProvider(owner, true);
    }

    /** Holds a token in the attachment of the JVM, whose close ends every use of the token except its release. */
    static int hold(long[] token) {
        return nativeHold(token);
    }

    static int releaseToken(long[] owner) {
        return nativeRelease(owner);
    }

    // The action releases a copy of the words, so the registration never keeps them reachable. Nothing can receive a failure once the collector releases a reference, so its status is not reported.
    private static PolyGlueCleaner.Registration watch(long[] owner) {
        long[] copy = owner.clone();
        return PolyGlueCleaner.register(owner, () -> nativeRelease(copy));
    }

    private static native int nativeHold(long[] token);

    private static native int nativeRelease(long[] owner);

    private static native int nativeRetain(long[] borrowed, long[] retained);
}
