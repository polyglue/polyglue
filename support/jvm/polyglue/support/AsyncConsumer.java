package polyglue.support;

import java.nio.charset.StandardCharsets;
import java.util.concurrent.atomic.AtomicReference;

/** Receives the outcome of one async call that native code runs. Native code calls materialize with the result and then complete with the status, and the outcome runs once. */
public final class AsyncConsumer<T> {
    /** Decodes the result words and byte slots of an async call. */
    public interface Decoder<T> {
        T decode(long[] words, byte[][] bytes);
    }

    /** Starts the native operation with the cancellation token the call observes. */
    public interface Starter {
        int start(long[] token, AsyncConsumer<?> consumer);
    }

    /** Receives the value of a call that succeeded or the error of one that failed, once, on the thread that completes the call. */
    public interface Outcome<T> {
        void succeed(T value);

        void fail(PolyGlueRuntimeError error);
    }

    /** Requests the cancellation source of a running call, which the native operation observes. A second request and a request after the call ended do nothing. */
    public static final class Call {
        private final AtomicReference<long[]> storedSource;

        private Call(long[] source) {
            storedSource = new AtomicReference<>(source);
        }

        public void cancel() {
            release(true);
        }

        private void release(boolean cancel) {
            long[] source = storedSource.getAndSet(null);

            if (source != null) {
                nativeReleaseSource(source, cancel);
            }
        }
    }

    private final Decoder<T> storedDecoder;
    private final Outcome<T> storedOutcome;
    private final Call storedCall;
    private final long[] storedToken;
    private CancellationToken storedDeclared;
    private long[] storedObserver;
    private T storedValue;
    private boolean storedMaterialized;
    private PolyGlueRuntimeError storedFailure;

    private AsyncConsumer(Decoder<T> decoder, Outcome<T> outcome, long[] source, long[] token) {
        storedDecoder = decoder;
        storedOutcome = outcome;
        storedCall = new Call(source);
        storedToken = token;
    }

    // The call observes one token: its own source, which a declared token also requests when it is cancelled. A call that fails to start reports its status through the outcome before this returns.
    public static <T> Call start(PolyGlueContext context, CancellationToken declared, Decoder<T> decoder, Starter starter, Outcome<T> outcome) {
        long[] source = new long[4];
        long[] token = new long[4];

        try {
            PolyGlueRuntimeError.check(nativeCancellation(context.token(), source, token));
        } catch (PolyGlueRuntimeError error) {
            outcome.fail(error);
            return new Call(null);
        }

        AsyncConsumer<T> consumer = new AsyncConsumer<>(decoder, outcome, source, token);

        if (declared != null) {
            long[] observer = new long[4];
            int linked = consumer.link(declared, source, observer);

            if (linked != 0) {
                consumer.complete(linked, null, null, null);
                return consumer.storedCall;
            }

            consumer.storedObserver = observer;
        }

        int status = consumer.begin(starter);

        if (status != 0) {
            consumer.complete(status, null, null, null);
        }

        return consumer.storedCall;
    }

    // A reference that was already released fails the start before native code runs, and the outcome receives that error.
    private int begin(Starter starter) {
        try {
            return starter.start(storedToken, this);
        } catch (PolyGlueRuntimeError error) {
            storedFailure = error;
            return error.getStatus().getCode();
        }
    }

    // The call keeps its own reference to the declared token, because the application may release its own while the call runs.
    private int link(CancellationToken declared, long[] source, long[] observer) {
        try {
            storedDeclared = declared.retain();
            return nativeLink(storedDeclared.borrow(), source, observer);
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus().getCode();
        }
    }

    int materialize(long[] words, byte[][] bytes) {
        try {
            storedValue = storedDecoder.decode(words, bytes);
            storedMaterialized = true;
            return 0;
        } catch (PolyGlueRuntimeError error) {
            storedFailure = error;
        } catch (OutOfMemoryError error) {
            storedFailure = new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
        } catch (RuntimeException error) {
            storedFailure = new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
            storedFailure.initCause(error);
        }

        return storedFailure.getStatus().getCode();
    }

    // Native code calls this once, after the operation ends, so the call releases its source and token before the outcome runs. A failure carries the operation, phase and message the failing side published, or null parts when it published none.
    void complete(int status, byte[] operation, byte[] phase, byte[] message) {
        final boolean cancelled = status == 0 && declaredCancelled();
        storedCall.release(false);
        nativeReleaseToken(storedToken);

        if (storedDeclared != null) {
            storedDeclared.release();
            storedDeclared = null;
        }

        if (storedObserver != null) {
            nativeReleaseObserver(storedObserver);
            storedObserver = null;
        }

        if (cancelled) {
            storedOutcome.fail(new PolyGlueRuntimeError(PolyGlueStatus.Cancelled));
            return;
        }

        // This side refused the start or the result, so its own error says why.
        if (storedFailure != null) {
            storedOutcome.fail(storedFailure);
            return;
        }

        if (status != 0) {
            final PolyGlueErrorDetails details = operation != null && phase != null && message != null ? new PolyGlueErrorDetails(new String(operation, StandardCharsets.UTF_8), new String(phase, StandardCharsets.UTF_8), new String(message, StandardCharsets.UTF_8)) : null;
            storedOutcome.fail(new PolyGlueRuntimeError(PolyGlueStatus.of(status), details));
            return;
        }

        if (!storedMaterialized) {
            storedOutcome.fail(new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor));
            return;
        }

        storedOutcome.succeed(storedValue);
    }

    // The implementation can see the declared token cancelled and complete before the request reaches the source of the call, and that success never wins. A token of a closed context answers nothing, so the outcome stays as it is.
    private boolean declaredCancelled() {
        if (storedDeclared == null) {
            return false;
        }

        try {
            return storedDeclared.isCancelled();
        } catch (PolyGlueRuntimeError error) {
            return false;
        }
    }

    private static native int nativeCancellation(long[] context, long[] source, long[] token);

    private static native void nativeReleaseSource(long[] source, boolean cancel);

    private static native void nativeReleaseToken(long[] token);

    private static native int nativeLink(long[] declared, long[] source, long[] observer);

    private static native void nativeReleaseObserver(long[] observer);
}
