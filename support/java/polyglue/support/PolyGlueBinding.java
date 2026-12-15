package polyglue.support;

/** Carries the provider an implementation of a derived interface binds to when it crosses as a base interface. Only generated code creates and reads it. */
public final class PolyGlueBinding {
    private final PolyGlueContext storedContext;
    private PolyGlueProvider storedProvider;

    public PolyGlueBinding(PolyGlueContext context) {
        storedContext = context;
    }

    public PolyGlueContext context() {
        return storedContext;
    }

    public void provide(PolyGlueProvider provider) {
        storedProvider = provider;
    }

    // An override of polyglueProvide that binds nothing breaks the crossing, so it fails instead of binding a narrower interface.
    public PolyGlueProvider take() {
        if (storedProvider == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidState);
        }

        return storedProvider;
    }
}
