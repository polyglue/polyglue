package polyglue.support;

/** Every interface has one service slot in the process. Any language can set it, the last implementation set wins and every caller reaches it. */
public final class ServiceRegistry {
    private ServiceRegistry() {}

    /** Sets the implementation that every language reaches. */
    public static <T> void set(Class<T> type, T implementation) {
        Services.set(type, implementation, null);
    }

    /** Gets the service, which reaches the current implementation at every call, so it can be obtained before any language sets one. */
    public static <T> T get(Class<T> type) {
        return type.cast(Services.get(type));
    }

    public static void clear(Class<?> type) {
        Services.clear(type);
    }

    public static boolean contains(Class<?> type) {
        return Services.contains(type);
    }

    /**
     * Detaches Kotlin and Java from the process: clears the services they set and waits until native code has released every Kotlin and Java object it holds. Services that other languages set keep working.
     *
     * <p>It fails with DrainPending when native code still holds an object after the time limit. The JVM then stays closing, and another call goes on waiting. The references Kotlin and Java still hold fail with ClosedAttachment, and after a successful close the next use attaches the JVM again.
     */
    public static void close(long timeoutMillis) {
        Services.close(timeoutMillis);
    }
}
