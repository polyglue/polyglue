package polyglue.support;

import java.lang.ref.PhantomReference;
import java.lang.ref.ReferenceQueue;
import java.util.Collections;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Frees a native part once the collector finds its owner unreachable.
 *
 * <p>java.lang.ref.Cleaner needs Android API 33, so the support keeps its own phantom references. One daemon thread waits on their queue. It starts with a registration and ends when no owner is left, because a running thread would keep the class loader of the app loaded forever.
 */
final class NativeCleaner extends PhantomReference<Object> {
    private static final ReferenceQueue<Object> QUEUE = new ReferenceQueue<>();
    // ConcurrentHashMap.newKeySet() needs Android API 24.
    private static final Set<NativeCleaner> REGISTRATIONS = Collections.newSetFromMap(new ConcurrentHashMap<>());

    // The thread stays this long without an owner, so an app that creates and frees one object at a time does not start a thread for each.
    private static final long IDLE_MILLIS = 1000;

    private static boolean running;

    private final Runnable storedAction;

    private NativeCleaner(Object owner, Runnable action) {
        super(owner, QUEUE);
        storedAction = action;
    }

    /** Runs the action once the owner becomes unreachable. The action must not reach the owner, or the owner would never become unreachable. */
    static void register(Object owner, Runnable action) {
        REGISTRATIONS.add(new NativeCleaner(owner, action));
        start();
    }

    private static synchronized void start() {
        if (running) {
            return;
        }

        Thread worker = new Thread(NativeCleaner::drain, "PolyGlue cleaner");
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
            NativeCleaner registration = next();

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
    private static NativeCleaner next() {
        try {
            return (NativeCleaner) (REGISTRATIONS.isEmpty() ? QUEUE.remove(IDLE_MILLIS) : QUEUE.remove());
        } catch (InterruptedException error) {
            return null;
        }
    }
}
