package polyglue.support;

/**
 * Names an implementation without keeping it alive (section 12).
 *
 * <p>lock() returns the implementation while some owner still holds it, or null after its last owner has gone. The collector releases the weak ticket once nothing refers to it, and release() releases it at once.
 *
 * @param <T> the interface the weak reference names
 */
public final class PolyGlueWeakRef<T> {
    /** Opens a live owner token as the interface. Generated code passes it as a lambda. */
    public interface Open<T> {
        T open(long[] owner);
    }

    private final PolyGlueHandle storedHandle;
    private final Open<T> storedOpen;

    private PolyGlueWeakRef(PolyGlueHandle handle, Open<T> open) {
        storedHandle = handle;
        storedOpen = open;
    }

    /**
     * Weakens a reference that crosses as a native provider. A Java implementation has no native owner to weaken, so it fails with an invalid argument error.
     *
     * @param value the reference to weaken
     * @param open opens a live owner token as the interface
     * @param <T> the interface the weak reference names
     * @return a weak reference that never keeps the implementation alive
     */
    public static <T> PolyGlueWeakRef<T> weaken(T value, Open<T> open) {
        if (!(value instanceof PolyGlueReference)) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }

        long[] owner = ((PolyGlueReference) value).polyglueOwner().borrow();
        return new PolyGlueWeakRef<>(keep(weak -> nativeWeaken(owner, weak)), open);
    }

    /**
     * Takes over a weak ticket that native code returned. An empty ticket names no implementation.
     *
     * @param words the words that hold the ticket
     * @param offset the first word of the ticket
     * @param open opens a live owner token as the interface
     * @param <T> the interface the weak reference names
     * @return the weak reference that owns the ticket
     */
    public static <T> PolyGlueWeakRef<T> adopt(long[] words, int offset, Open<T> open) {
        long[] weak = java.util.Arrays.copyOfRange(words, offset, offset + 4);
        return new PolyGlueWeakRef<>(empty(weak) ? null : keep(weak), open);
    }

    /**
     * Retains a weak ticket that native code lends a Java implementation for one call, so the implementation may keep it.
     *
     * @param words the words that hold the ticket
     * @param offset the first word of the ticket
     * @param open opens a live owner token as the interface
     * @param <T> the interface the weak reference names
     * @return the weak reference that owns its own ticket
     */
    public static <T> PolyGlueWeakRef<T> retained(long[] words, int offset, Open<T> open) {
        long[] weak = java.util.Arrays.copyOfRange(words, offset, offset + 4);

        if (empty(weak)) {
            return new PolyGlueWeakRef<>(null, open);
        }

        return new PolyGlueWeakRef<>(keep(retained -> nativeRetain(weak, retained)), open);
    }

    /**
     * Inside a value, a Java implementation retains the weak ticket its caller lent, and a caller adopts the weak ticket a native call returned.
     *
     * @param words the words that hold the ticket
     * @param offset the first word of the ticket
     * @param exchange the exchange of the call that carries the value
     * @param open opens a live owner token as the interface
     * @param <T> the interface the weak reference names
     * @return the weak reference that owns its ticket
     */
    public static <T> PolyGlueWeakRef<T> fromWords(long[] words, int offset, PolyGlueExchange exchange, Open<T> open) {
        if (exchange.isImplementation()) {
            return retained(words, offset, open);
        }

        exchange.claim(words, offset);
        return adopt(words, offset, open);
    }

    /**
     * Inside a value, a caller lends its weak ticket for the call, and a Java implementation transfers a new weak ticket that native code releases.
     *
     * @param value the weak reference the value holds
     * @param exchange the exchange of the call that carries the value
     * @return the words of the ticket
     */
    public static long[] toWords(PolyGlueWeakRef<?> value, PolyGlueExchange exchange) {
        if (!exchange.isImplementation()) {
            return value.borrow();
        }

        long[] weak = value.transfer();

        if (!empty(weak)) {
            exchange.track(weak, PolyGlueWeakRef::releaseToken);
        }

        return weak;
    }

    private static PolyGlueHandle keep(NativeCall create) {
        long[] weak = new long[4];
        PolyGlueRuntimeError.check(create.call(weak));
        return keep(weak);
    }

    private static PolyGlueHandle keep(long[] weak) {
        return PolyGlueHandle.keep(weak, PolyGlueWeakRef::nativeRelease);
    }

    static int releaseToken(long[] weak) {
        return nativeRelease(weak);
    }

    /**
     * Whether this reference names no implementation at all.
     *
     * @return true when the reference is empty
     */
    public boolean isEmpty() {
        return storedHandle == null;
    }

    /**
     * The implementation while it lives, or null after its last owner has gone.
     *
     * @return the implementation, or null
     */
    public T lock() {
        if (storedHandle == null) {
            return null;
        }

        long[] owner = new long[4];
        long[] present = new long[1];
        PolyGlueRuntimeError.check(nativeUpgrade(storedHandle.borrow(), owner, present));

        if (present[0] == 0L) {
            return null;
        }

        return storedOpen.open(owner);
    }

    /** Releases the weak ticket at once. A second call does nothing, and a later use fails with a stale handle. The implementation is not affected. */
    public void release() {
        if (storedHandle != null) {
            storedHandle.release();
        }
    }

    /**
     * The words of the weak ticket, which a caller lends for one call. An empty reference crosses as an empty token.
     *
     * @return the ticket words
     */
    public long[] borrow() {
        return storedHandle == null ? new long[4] : storedHandle.borrow();
    }

    /**
     * A new weak ticket for a native caller, which owns it from then on, so this reference stays usable.
     *
     * @return the words of the new ticket
     */
    public long[] transfer() {
        if (storedHandle == null) {
            return new long[4];
        }

        long[] output = new long[4];
        PolyGlueRuntimeError.check(nativeRetain(storedHandle.borrow(), output));
        return output;
    }

    static boolean empty(long[] weak) {
        for (long word : weak) {
            if (word != 0L) {
                return false;
            }
        }

        return true;
    }

    private static native int nativeWeaken(long[] owner, long[] output);

    private static native int nativeUpgrade(long[] weak, long[] owner, long[] present);

    private static native int nativeRetain(long[] weak, long[] output);

    private static native int nativeRelease(long[] weak);
}
