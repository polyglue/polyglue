package polyglue.support;

import java.util.ArrayList;
import java.util.List;

/** Says how interface references cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result. */
public final class PolyGlueExchange implements AutoCloseable {
    private final boolean storedImplementation;
    private final List<AutoCloseable> storedLent = new ArrayList<>();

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

    public List<AutoCloseable> lent() {
        return storedLent;
    }

    /** Closes the providers lent for the call, once the call has returned. */
    @Override
    public void close() {
        for (AutoCloseable provider : storedLent) {
            try {
                provider.close();
            } catch (RuntimeException error) {
                throw error;
            } catch (Exception error) {
                throw new IllegalStateException(error);
            }
        }

        storedLent.clear();
    }
}
