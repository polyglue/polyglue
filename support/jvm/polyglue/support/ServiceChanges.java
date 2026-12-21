package polyglue.support;

/**
 * Observes one service slot until close() is called.
 *
 * <p>The listener runs once when observation starts, so it can read the current values, and then after every set, clear and notify of the slot, on the thread that made the change. A listener that throws reaches the uncaught exception handler of that thread, and observation goes on.
 */
public final class ServiceChanges implements AutoCloseable {
    /** Opens the observation through the generated binding of one slot. */
    @FunctionalInterface
    public interface Subscribe {
        int subscribe(Object observer, long[] observation);
    }

    private long[] storedObservation;

    private ServiceChanges(long[] observation) {
        storedObservation = observation;
    }

    public static ServiceChanges open(Runnable listener, Subscribe subscribe) {
        java.util.Objects.requireNonNull(listener, "listener");
        PolyGlueBinary.load();
        long[] observation = new long[4];
        PolyGlueRuntimeError.check(subscribe.subscribe(new Observer(listener), observation));
        ServiceChanges changes = new ServiceChanges(observation);
        Observer.deliver(listener);
        return changes;
    }

    /** Stops the observation. The listener may still run once if a change is being delivered. A second call does nothing. */
    @Override
    public void close() {
        long[] observation;

        synchronized (this) {
            observation = storedObservation;
            storedObservation = null;
        }

        if (observation != null) {
            PolyGlueRuntimeError.check(nativeClose(observation));
        }
    }

    // Native code calls signal() on the thread that changed the slot.
    private static final class Observer {
        private final Runnable storedListener;

        Observer(Runnable listener) {
            storedListener = listener;
        }

        @SuppressWarnings("unused")
        void signal() {
            deliver(storedListener);
        }

        static void deliver(Runnable listener) {
            try {
                listener.run();
            } catch (RuntimeException | Error error) {
                Thread thread = Thread.currentThread();
                thread.getUncaughtExceptionHandler().uncaughtException(thread, error);
            }
        }
    }

    private static native int nativeClose(long[] observation);
}
