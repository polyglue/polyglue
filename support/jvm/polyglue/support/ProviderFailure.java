package polyglue.support;

import java.util.concurrent.CancellationException;

/** The status and details that native code receives for a failure of a JVM implementation. */
public final class ProviderFailure {
    private final int storedStatus;
    private final byte[][] storedDetails;

    private ProviderFailure(PolyGlueStatus status, byte[][] details) {
        storedStatus = status.getCode();
        storedDetails = details;
    }

    /** A failure without a message, which its caller reads from the status alone. */
    public static ProviderFailure of(PolyGlueStatus status) {
        return new ProviderFailure(status, null);
    }

    /** A PolyGlueRuntimeError keeps its status and details, a cancellation has none, and any other failure carries its own message. */
    public static ProviderFailure of(Throwable failure) {
        if (failure instanceof CancellationException) {
            return of(PolyGlueStatus.Cancelled);
        }

        final byte[][] details = new byte[3][];

        if (failure instanceof PolyGlueRuntimeError error) {
            error.record(details);
            return new ProviderFailure(error.getStatus(), details);
        }

        PolyGlueRuntimeError.record(details, failure);
        return new ProviderFailure(failure instanceof OutOfMemoryError ? PolyGlueStatus.ResourceExhausted : PolyGlueStatus.ProviderFailed, details);
    }

    public int status() {
        return storedStatus;
    }

    /** The operation, phase and message as UTF-8, or null when only the status crosses. */
    public byte[][] details() {
        return storedDetails;
    }
}
