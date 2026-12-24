package polyglue.support;

/** The native calls of one stream a JVM consumer reads. The Java and Kotlin layers request one item at a time, watch the subscription while it has no event and decode each event through generated code. */
public final class StreamSubscription {
    /** Takes the next event of a subscription. Generated code decodes the item of each stream type. */
    public interface Take<T> {
        StreamEvent<T> take(long[] subscription);
    }

    /** Owns the source of a stream until one consumer subscribes. The collector releases a source nobody subscribed to, and subscribing consumes it, so a second subscription fails with a stale handle. */
    public static final class Source {
        private final PolyGlueHandle storedHandle;

        public Source(long[] words) {
            storedHandle = PolyGlueHandle.keep(words, StreamSubscription::nativeRelease);
        }

        /** Writes the subscription words and returns the status of the subscription. */
        public int subscribe(long[] subscription) {
            try {
                return nativeSubscribe(storedHandle.transfer(), subscription);
            } catch (PolyGlueRuntimeError error) {
                return error.getStatus().getCode();
            }
        }
    }

    private StreamSubscription() {}

    public static int request(long[] subscription, long count) {
        return nativeRequest(subscription, count);
    }

    /** Native code calls signal() on the given object from any thread once the subscription has an event. */
    public static int watch(long[] subscription, Object signal) {
        return nativeWatch(subscription, signal);
    }

    public static int cancel(long[] subscription) {
        return nativeCancel(subscription);
    }

    public static int release(long[] subscription) {
        return nativeRelease(subscription);
    }

    private static native int nativeSubscribe(long[] source, long[] output);

    private static native int nativeRequest(long[] subscription, long count);

    private static native int nativeWatch(long[] subscription, Object signal);

    private static native int nativeCancel(long[] subscription);

    private static native int nativeRelease(long[] ticket);
}
