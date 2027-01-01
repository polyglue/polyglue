package polyglue.support;

/** The functions behind the ServiceRegistry of Kotlin and Java. */
public final class Services {
    private Services() {}

    /** The scope runs the coroutines of a Kotlin implementation, and it is null for the default one. */
    public static native void set(Class<?> type, Object implementation, Object scope);

    public static native Object get(Class<?> type);

    public static native void clear(Class<?> type);

    public static native boolean contains(Class<?> type);

    public static native void close(long timeoutMillis);
}
