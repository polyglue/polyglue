package polyglue.support;

/** Reads the state of one async operation that a JVM implementation provides. The Java and Kotlin layers run the implementation and report its outcome. */
public final class AsyncProvider {
    private AsyncProvider() {}

    /** Whether the caller cancelled the operation before the implementation started it. */
    public static boolean cancelled(long[] execution) {
        return nativeCancelled(execution);
    }

    private static native boolean nativeCancelled(long[] execution);
}
