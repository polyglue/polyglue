package conformance.pairs;

import java.util.concurrent.atomic.AtomicInteger;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceChanges;
import polyglue.support.ServiceRegistry;

/** Reaches the clerk of a partner through its slot from Java and records each passed case. */
final class JavaSlotConsumer {
    private final SlotPartner partner;
    private final String provider;
    private final JavaRecorder recorder;

    JavaSlotConsumer(SlotPartner partner, String provider) {
        this.partner = partner;
        this.provider = provider;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        ServiceRegistry.clear(Clerk.class);
        Clerk clerk = ServiceRegistry.get(Clerk.class);
        require(isEmpty(clerk), "missing-service");
        AtomicInteger signals = new AtomicInteger();
        ServiceChanges observation = ServiceRegistry.observe(Clerk.class, signals::incrementAndGet);
        boolean set = signaled(signals, () -> partner.setClerk(1));
        require(holds(clerk, 1), "set");
        boolean notified = signaled(signals, partner::notifyClerk);
        partner.setClerk(2);
        require(holds(clerk, 2), "replace");
        observation.close();
        int count = signals.get();
        partner.clearClerk();
        require(set && notified && signals.get() == count, "observe");
        require(isEmpty(clerk), "clear");
    }

    static boolean isEmpty(Clerk clerk) {
        return isEmpty(clerk, PolyGlueStatus.MissingService);
    }

    /** Java and Kotlin share one attachment, so once Kotlin detaches, the clerk that Java holds ends too. */
    static boolean isDetached(Clerk clerk, String provider) {
        return isEmpty(clerk, provider.equals("kotlin") ? PolyGlueStatus.ClosedAttachment : PolyGlueStatus.MissingService);
    }

    private static boolean isEmpty(Clerk clerk, PolyGlueStatus expected) {
        return !ServiceRegistry.contains(Clerk.class) && JavaRecorder.failure(clerk::name) == expected;
    }

    private boolean holds(Clerk clerk, int number) {
        return ServiceRegistry.contains(Clerk.class) && clerk.name().equals(provider + ":" + number);
    }

    private static boolean signaled(AtomicInteger signals, Runnable change) {
        int count = signals.get();
        change.run();
        long deadline = System.nanoTime() + 10_000_000_000L;

        while (signals.get() == count && System.nanoTime() < deadline) {
            Thread.onSpinWait();
        }

        return signals.get() > count;
    }

    private void require(boolean condition, String name) {
        recorder.require(condition, "services.slot." + name, "input-output");
    }
}
