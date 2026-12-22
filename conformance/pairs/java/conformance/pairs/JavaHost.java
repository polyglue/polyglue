package conformance.pairs;

/** Java as one host of the process. */
public final class JavaHost {
    private JavaHost() {}

    public static void join() {
        Roster.join("java", new JavaPartner());
        Roster.joinStamps("java", new JavaStampPartner());
    }

    public static void verify(String provider) {
        new JavaConsumer(Roster.find(provider), provider).verify();
        new JavaStampConsumer(Roster.findStamps(provider), provider).verify();
    }
}
