package polyglue.support;

import java.lang.ref.PhantomReference;
import java.lang.ref.ReferenceQueue;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Releases a native reference once the collector finds its owner unreachable.
 *
 * <p>java.lang.ref.Cleaner needs Android API 33, so the support keeps its own phantom references. One daemon thread, started by the first registration, waits on the reference queue and runs each release once. A native object whose last reference it drops is destroyed on that thread, as when any other thread drops it, and a Java implementation that loses its last reference only drops its JNI global reference there.
 */
final class PolyGlueCleaner {
    private static final ReferenceQueue<Object> QUEUE = new ReferenceQueue<>();
    private static final Set<Registration> REGISTRATIONS = ConcurrentHashMap.newKeySet();

    static {
        Thread worker = new Thread(PolyGlueCleaner::drain, "PolyGlue cleaner");
        worker.setDaemon(true);
        worker.start();
    }

    private PolyGlueCleaner() {}

    /** Runs the action once the owner becomes unreachable. The action must not reach the owner, or the owner would never become unreachable. */
    static Registration register(Object owner, Runnable action) {
        Registration registration = new Registration(owner, action);
        REGISTRATIONS.add(registration);
        return registration;
    }

    private static void drain() {
        while (true) {
            try {
                Registration registration = (Registration) QUEUE.remove();

                if (REGISTRATIONS.remove(registration)) {
                    registration.storedAction.run();
                }
            } catch (InterruptedException error) {
                Thread.currentThread().interrupt();
                return;
            }
        }
    }

    /** One registered owner. Removing it before the collector enqueues it means its action never runs. */
    static final class Registration extends PhantomReference<Object> {
        private final Runnable storedAction;

        private Registration(Object owner, Runnable action) {
            super(owner, QUEUE);
            storedAction = action;
        }

        void unregister() {
            REGISTRATIONS.remove(this);
            clear();
        }
    }
}
