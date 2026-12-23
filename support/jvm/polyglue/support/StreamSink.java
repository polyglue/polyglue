package polyglue.support;

/** The native calls of one stream a JVM implementation produces. Native code owns its source, and the Java and Kotlin layers offer each item, watch the producer while the stream has no room and end it once. */
public final class StreamSink {
    /** Offers one item to the native stream. Generated code encodes the item of each stream type. */
    public interface Offer<T> {
        int offer(long[] producer, T item);
    }

    private final long[] storedProducer;

    private StreamSink(long[] producer) {
        storedProducer = producer;
    }

    /** Creates the stream and writes the source ticket that native code takes over. */
    public static StreamSink create(long[] source) {
        long[] producer = new long[4];
        PolyGlueRuntimeError.check(nativeCreate(producer, source));
        return new StreamSink(producer);
    }

    public <T> int offer(Offer<T> offer, T item) {
        return offer.offer(storedProducer, item);
    }

    /** Native code calls signal() on the given object from any thread once the stream has room again or its subscriber went away. */
    public int watch(Object signal) {
        return nativeWatch(storedProducer, signal);
    }

    /** Native code calls signal() on the given object from any thread once the reader cancels the stream or drops it unread, also while the producer has nothing to offer. It never calls it after the stream ended. */
    public int watchCancel(Object signal) {
        return nativeWatchCancel(storedProducer, signal);
    }

    public int end(int status) {
        return nativeEnd(storedProducer, status);
    }

    /** Ends the stream with a failure whose message the reader receives. A PolyGlueRuntimeError keeps its status and details, and any other failure is a provider failure with the failure's own message. */
    public int fail(Throwable failure) {
        final ProviderFailure reported = ProviderFailure.of(failure);
        return nativeFail(storedProducer, reported.status(), reported.details());
    }

    public int release() {
        return nativeRelease(storedProducer);
    }

    private static native int nativeCreate(long[] producer, long[] source);

    private static native int nativeWatch(long[] producer, Object signal);

    private static native int nativeWatchCancel(long[] producer, Object signal);

    private static native int nativeEnd(long[] producer, int status);

    private static native int nativeFail(long[] producer, int status, byte[][] failure);

    private static native int nativeRelease(long[] producer);
}
