package polyglue.support;

/** The reading end of a native stream. */
public final class NativeStream extends NativeObject {
    /** What {@link #next()} returns while the producer has no item. */
    public static final Object PENDING = new Object();

    /** What {@link #next()} returns after the last item. */
    public static final Object END = new Object();

    private NativeStream(long address) {
        super(address);
    }

    /** Takes the only subscription of the stream, so a second one fails. */
    public native void subscribe();

    public native void request(long count);

    /** The next item, PENDING or END. The failure of the producer is thrown. */
    public Object next() {
        return next(PENDING, END);
    }

    /** Runs the action once, from any thread, when next has an answer. */
    public native void watch(Runnable ready);

    public native void cancel();

    public void release() {
        releaseNative();
    }

    private native Object next(Object pending, Object end);
}
