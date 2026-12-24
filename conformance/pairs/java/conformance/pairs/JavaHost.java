package conformance.pairs;

import polyglue.support.ServiceRegistry;

/** Java as one host of the process. */
public final class JavaHost {
    private JavaHost() {}

    public static void join() {
        Roster.join("java", new JavaPartner());
        Roster.joinStamps("java", new JavaStampPartner());
        Roster.joinModels("java", new JavaModelPartner());
        Roster.joinObjects("java", new JavaObjectPartner());
        Roster.joinFlows("java", new JavaFlowPartner());
        Roster.joinBuffers("java", new JavaBufferPartner());
        Roster.joinSlots("java", new JavaSlotPartner());
        Roster.joinTravels("java", new JavaTravelPartner());
    }

    public static void verify(String provider) {
        new JavaConsumer(Roster.find(provider), provider).verify();
        new JavaStampConsumer(Roster.findStamps(provider), provider).verify();
        new JavaModelConsumer(Roster.findModels(provider), provider).verify();
        new JavaObjectConsumer(Roster.findObjects(provider), provider).verify();
        new JavaFlowConsumer(Roster.findFlows(provider), provider).verify();
        new JavaBufferConsumer(Roster.findBuffers(provider), provider).verify();
        new JavaSlotConsumer(Roster.findSlots(provider), provider).verify();
        new JavaTravelConsumer(Roster.findTravels(provider), provider).verify();
    }

    /** Puts a clerk of Java in its slot, in the attachment that Java and Kotlin share. */
    public static void attach() {
        ServiceRegistry.set(Clerk.class, new JavaClerk(9));
    }

    /** Calls the clerk of a host before it detaches, and returns the check that finds the slot empty after that. */
    public static Runnable meet(String provider) {
        Clerk clerk = ServiceRegistry.get(Clerk.class);

        if (!clerk.name().equals(provider + ":9")) {
            throw new IllegalStateException("The clerk of " + provider + " is not in the slot");
        }

        return () -> new JavaRecorder(provider).require(JavaSlotConsumer.isDetached(clerk, provider), "services.slot.host-detach", "input-output");
    }
}
