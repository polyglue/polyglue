package polyglue.support;

import java.util.Objects;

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

    public String getOperation() {
        return storedOperation;
    }

    public String getPhase() {
        return storedPhase;
    }

    public String getMessage() {
        return storedMessage;
    }

    @Override
    public boolean equals(Object other) {
        if (!(other instanceof PolyGlueErrorDetails)) {
            return false;
        }

        PolyGlueErrorDetails details = (PolyGlueErrorDetails) other;
        return Objects.equals(storedOperation, details.storedOperation) && Objects.equals(storedPhase, details.storedPhase) && Objects.equals(storedMessage, details.storedMessage);
    }

    @Override
    public int hashCode() {
        return Objects.hash(storedOperation, storedPhase, storedMessage);
    }

    @Override
    public String toString() {
        return "PolyGlueErrorDetails(operation=" + storedOperation + ", phase=" + storedPhase + ", message=" + storedMessage + ")";
    }
}
