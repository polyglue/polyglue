package polyglue.support;

/** Carries the provider an implementation of a derived interface binds to when it crosses as a base interface. Only generated code creates and reads it. */
public final class PolyGlueBinding {
    private final PolyGlueContext storedContext;
    private final Object storedScope;
    private PolyGlueProvider storedProvider;

    public PolyGlueBinding(PolyGlueContext context) {
        this(context, null);
    }

    // The scope is the coroutine scope of the Kotlin service set that stores the implementation, which only an async derived Kotlin interface reads. The runtime has no coroutines dependency, so it holds the scope untyped.
    public PolyGlueBinding(PolyGlueContext context, Object scope) {
        storedContext = context;
        storedScope = scope;
    }

    public PolyGlueContext context() {
        return storedContext;
    }

    public Object scope() {
        return storedScope;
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
