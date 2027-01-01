package conformance.pairs;

import polyglue.support.PolyGlueStatus;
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
        partner.setClerk(1);
        require(holds(clerk, 1), "set");
        partner.setClerk(2);
        require(holds(clerk, 2), "replace");
        partner.clearClerk();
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

    private void require(boolean condition, String name) {
        recorder.require(condition, "services.slot." + name, "input-output");
    }
}
