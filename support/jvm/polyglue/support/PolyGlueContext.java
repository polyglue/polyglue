package polyglue.support;

/** The token of a scope in the process runtime: the runtime itself, or the attachment of the JVM that generated code binds implementations in. */
public final class PolyGlueContext {
    private final long[] storedToken;

    PolyGlueContext(long[] token) {
        storedToken = token;
    }

    public long[] token() {
        return storedToken;
    }
}
