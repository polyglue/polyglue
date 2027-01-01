package polyglue.support;

/** Receives the answer of one async call once, from any thread. */
public interface AsyncOutcome {
    void succeed(Object value);

    void fail(PolyGlueRuntimeError error);
}
