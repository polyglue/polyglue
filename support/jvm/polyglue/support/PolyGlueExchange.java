package polyglue.support;

import java.util.ArrayList;
import java.util.List;

/** Says how interface references cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result. */
public final class PolyGlueExchange {
    private final boolean storedImplementation;
    private final List<PolyGlueProvider> storedLent = new ArrayList<>();
    private final List<Object> storedHeld = new ArrayList<>();

    private PolyGlueExchange(boolean implementation) {
        storedImplementation = implementation;
    }

    public static PolyGlueExchange caller() {
        return new PolyGlueExchange(false);
    }

    public static PolyGlueExchange implementation() {
        return new PolyGlueExchange(true);
    }

    public boolean isImplementation() {
        return storedImplementation;
    }

    /** The providers bound for the call, which the exchange releases once the call has returned. */
    public List<PolyGlueProvider> lent() {
        return storedLent;
    }

    /** The references, tokens and buffers a caller lends from its arguments. Holding them keeps their owner words reachable until the call returns, so the collector cannot release them during the call. */
    public List<Object> held() {
        return storedHeld;
    }

    public void release() {
        for (PolyGlueProvider provider : storedLent) {
            provider.release();
        }

        storedLent.clear();
        storedHeld.clear();
    }
}
