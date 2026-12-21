package polyglue.support;

import java.nio.charset.StandardCharsets;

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

    /** Throws the status of a C ABI code unless it is Ok. Generated code calls it after every native call. */
    public static void check(int code) {
        if (code != 0) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.of(code));
        }
    }

    /** Writes the details an implementation reports for its failure into the slots the native caller reads: operation, phase and message as UTF-8. */
    public void record(byte[][] failure) {
        if (storedDetails != null) {
            failure[0] = storedDetails.getOperation().getBytes(StandardCharsets.UTF_8);
            failure[1] = storedDetails.getPhase().getBytes(StandardCharsets.UTF_8);
            failure[2] = storedDetails.getMessage().getBytes(StandardCharsets.UTF_8);
            return;
        }

        failure[2] = getMessage().getBytes(StandardCharsets.UTF_8);
    }

    /** Any other exception from an implementation becomes a provider failure whose message is the exception's own message. */
    public static void record(byte[][] failure, Exception error) {
        final String message = error.getMessage();
        failure[2] = (message != null ? message : error.getClass().getName()).getBytes(StandardCharsets.UTF_8);
    }

    /** Native glue raises a failed call with the details the other side published. */
    static PolyGlueRuntimeError failure(int code, byte[] operation, byte[] phase, byte[] message) {
        final PolyGlueErrorDetails details = new PolyGlueErrorDetails(new String(operation, StandardCharsets.UTF_8), new String(phase, StandardCharsets.UTF_8), new String(message, StandardCharsets.UTF_8));
        return new PolyGlueRuntimeError(PolyGlueStatus.of(code), details);
    }
}
