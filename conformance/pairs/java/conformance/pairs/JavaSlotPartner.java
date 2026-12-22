package conformance.pairs;

import polyglue.support.ServiceRegistry;

/** The partner that Java implements for the service slot of Clerk. */
final class JavaSlotPartner implements SlotPartner {
    @Override
    public void setClerk(int number) {
        ServiceRegistry.set(Clerk.class, new JavaClerk(number));
    }

    @Override
    public void clearClerk() {
        ServiceRegistry.clear(Clerk.class);
    }

    @Override
    public void notifyClerk() {
        ServiceRegistry.notify(Clerk.class);
    }
}
