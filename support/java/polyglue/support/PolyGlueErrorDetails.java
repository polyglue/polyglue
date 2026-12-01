package polyglue.support;

/** The operation, phase and safe message that explain a failed call across languages. */
public final class PolyGlueErrorDetails {
    private final String storedOperation;
    private final String storedPhase;
    private final String storedMessage;

    public PolyGlueErrorDetails(String operation, String phase, String message) {
        storedOperation = operation;
        storedPhase = phase;
        storedMessage = message;
    }

    public String operation() {
        return storedOperation;
    }

    public String phase() {
        return storedPhase;
    }

    public String message() {
        return storedMessage;
    }
}
