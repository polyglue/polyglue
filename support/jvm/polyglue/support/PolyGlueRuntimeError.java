package polyglue.support;

import java.util.concurrent.CancellationException;

/** A PolyGlue call failed with a status other than Ok. */
public final class PolyGlueRuntimeError extends RuntimeException {
    private static final long serialVersionUID = 1L;

    private final PolyGlueStatus storedStatus;
    private final transient PolyGlueErrorDetails storedDetails;

    public PolyGlueRuntimeError(PolyGlueStatus status) {
        this(status, null);
    }

    public PolyGlueRuntimeError(PolyGlueStatus status, PolyGlueErrorDetails details) {
        super(details != null && !details.getMessage().isEmpty() ? details.getMessage() : "PolyGlue status " + status + " (" + status.getCode() + ")");

        if (status == PolyGlueStatus.Ok) {
            throw new IllegalArgumentException("A PolyGlue error never carries the Ok status");
        }

        storedStatus = status;
        storedDetails = details;
    }

    public PolyGlueStatus getStatus() {
        return storedStatus;
    }

    /** The details the failing side published, or null when it published none. */
    public PolyGlueErrorDetails getDetails() {
        return storedDetails;
    }

    /** The failure that a caller in another language receives for an exception. A PolyGlueRuntimeError keeps its status and details, and any other exception gives its message. */
    static PolyGlueRuntimeError of(Throwable failure) {
        if (failure instanceof PolyGlueRuntimeError) {
            return (PolyGlueRuntimeError) failure;
        }

        String message = failure.getMessage() != null ? failure.getMessage() : failure.getClass().getName();
        return new PolyGlueRuntimeError(statusOf(failure), new PolyGlueErrorDetails("", "provider", message));
    }

    private static PolyGlueStatus statusOf(Throwable failure) {
        if (failure instanceof CancellationException) {
            return PolyGlueStatus.Cancelled;
        }

        return failure instanceof OutOfMemoryError ? PolyGlueStatus.ResourceExhausted : PolyGlueStatus.ProviderFailed;
    }

    // Native code creates and reads the error through these members.
    static PolyGlueRuntimeError make(int code, String operation, String phase, String message) {
        boolean empty = operation.isEmpty() && phase.isEmpty() && message.isEmpty();
        return new PolyGlueRuntimeError(PolyGlueStatus.of(code), empty ? null : new PolyGlueErrorDetails(operation, phase, message));
    }

    int code() {
        return storedStatus.getCode();
    }

    String operation() {
        return storedDetails != null ? storedDetails.getOperation() : "";
    }

    String phase() {
        return storedDetails != null && !storedDetails.getPhase().isEmpty() ? storedDetails.getPhase() : "provider";
    }
}
