package polyglue.support;

import java.util.Arrays;
import java.util.function.ToIntFunction;

/** Owns one provider reference of the native runtime and releases it when closed. */
public final class PolyGlueProvider implements AutoCloseable {
    private long[] storedOwner;
    private final boolean storedOwning;

    private PolyGlueProvider(long[] owner, boolean owning) {
        storedOwner = owner;
        storedOwning = owning;
    }

    @Override
    public void close() {
        long[] released;

        synchronized (this) {
            released = storedOwner;
            storedOwner = null;
        }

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
    public synchronized long[] transfer() {
        long[] previous = borrow();
        storedOwner = null;
        return previous;
    }

    public static PolyGlueProvider acquire(ToIntFunction<long[]> attach) {
        long[] token = new long[4];
        PolyGlueProvider provider = new PolyGlueProvider(token, true);
        PolyGlueRuntimeError.check(attach.applyAsInt(token));
        return provider;
    }

    /** Takes over an owner token that native code returned, such as the result of a call. */
    public static PolyGlueProvider adopt(long[] words, int offset) {
        return new PolyGlueProvider(Arrays.copyOfRange(words, offset, offset + 4), true);
    }

    /** Retains an owner token that native code lends only for the current call. */
    public static PolyGlueProvider retain(long[] words, int offset) {
        long[] borrowed = Arrays.copyOfRange(words, offset, offset + 4);
        return acquire(owner -> nativeRetain(borrowed, owner));
    }

    private static native int nativeRelease(long[] owner);

    private static native int nativeRetain(long[] borrowed, long[] retained);
}
