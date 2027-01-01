package polyglue.example;

import polyglue.example.ledger.Checks;
import polyglue.example.ledger.Clock;
import polyglue.example.ledger.Ledger;
import polyglue.support.ServiceRegistry;

/** The app that {@link UnloadCheck} loads and unloads. C++ creates its named Java clock, Java holds a C++ object, and the app closes when it is done. */
public final class UnloadedApp {
    private UnloadedApp() {}

    public static void run() {
        System.loadLibrary("ledger");
        Ledger ledger = Ledger.create("bank");

        if (Checks.verifyClock() != 1 || !ServiceRegistry.contains(Clock.class)) {
            throw new IllegalStateException("C++ did not create the Java clock of " + ledger);
        }

        ServiceRegistry.close(5000);
    }
}
