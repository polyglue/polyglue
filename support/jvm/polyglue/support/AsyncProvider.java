package polyglue.support;

/** Reads the state of one async operation that a JVM implementation provides. The Java and Kotlin layers run the implementation and report its outcome. */
public final class AsyncProvider {
    /** Ends the operation once, with status 0 when its result words hold the value, or with the status and details of the implementation's failure. */
    @FunctionalInterface
    public interface Finish {
        void finish(int status, byte[][] failure);
    }

    private AsyncProvider() {}

    /** Whether the caller cancelled the operation before the implementation started it. */
    public static boolean cancelled(long[] execution) {
        return nativeCancelled(execution);
    }

    /** Native code calls signal() on the given object from any thread once the caller cancels the running operation, at once if it already did. It never calls it after the operation ended. */
    public static void watch(long[] execution, Object signal) {
        PolyGlueRuntimeError.check(nativeWatch(execution, signal));
    }

    public static void succeed(Finish finish) {
        finish.finish(0, null);
    }

    public static void fail(Finish finish, ProviderFailure failure) {
        finish.finish(failure.status(), failure.details());
    }

    private static native int nativeWatch(long[] execution, Object signal);

    private static native boolean nativeCancelled(long[] execution);
}
