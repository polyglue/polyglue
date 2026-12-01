package polyglue.support;

/** The token of the process runtime that generated code binds providers in. */
public final class PolyGlueContext {
    private final long[] storedToken;

    PolyGlueContext(long[] token) {
        storedToken = token;
    }

    public long[] token() {
        return storedToken;
    }
}
