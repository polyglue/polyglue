package polyglue.support;

import java.lang.ref.PhantomReference;
import java.lang.ref.ReferenceQueue;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Releases a native reference once the collector finds its owner unreachable.
 *
 * <p>java.lang.ref.Cleaner needs Android API 33, so the support keeps its own phantom references. One daemon thread waits on the reference queue and runs each release once. It starts with a registration and ends when no owner is left, because a running thread would keep the class loader of the app loaded forever. A native object whose last reference it drops is destroyed on that thread, as when any other thread drops it, and a Java implementation that loses its last reference only drops its JNI global reference there.
 */
final class PolyGlueCleaner {
    private static final ReferenceQueue<Object> QUEUE = new ReferenceQueue<>();
    private static final Set<Registration> REGISTRATIONS = ConcurrentHashMap.newKeySet();

    // The thread stays this long without an owner, so an app that creates and releases one object at a time does not start a thread for each.
    private static final long IDLE_MILLIS = 1000;

    private static boolean running;

    private PolyGlueCleaner() {}

    /** Runs the action once the owner becomes unreachable. The action must not reach the owner, or the owner would never become unreachable. */
    static Registration register(Object owner, Runnable action) {
        Registration registration = new Registration(owner, action);
        REGISTRATIONS.add(registration);
        start();
        return registration;
    }

    private static synchronized void start() {
        if (running) {
            return;
        }

        Thread worker = new Thread(PolyGlueCleaner::drain, "PolyGlue cleaner");
        worker.setDaemon(true);
        worker.start();
        running = true;
    }

    // A registration is added before it asks for the thread, so either this check sees it or its start sees no thread.
    private static synchronized boolean finish() {
        running = !REGISTRATIONS.isEmpty();
        return !running;
    }

    private static void drain() {
        while (true) {
            Registration registration = next();

            if (registration == null) {
                if (finish()) {
                    return;
                }
            } else if (REGISTRATIONS.remove(registration)) {
                registration.storedAction.run();
            }
        }
    }

    // Null when no owner is left. No one has a reason to stop this thread, so an interrupt only makes it look again.
    private static Registration next() {
        try {
            return (Registration) (REGISTRATIONS.isEmpty() ? QUEUE.remove(IDLE_MILLIS) : QUEUE.remove());
        } catch (InterruptedException error) {
            return null;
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
            boolean removed = REGISTRATIONS.remove(this);
            clear();

            // The thread waits without a limit while an owner is left, so the last one wakes it.
            if (removed && REGISTRATIONS.isEmpty()) {
                enqueue();
            }
        }
    }
}
