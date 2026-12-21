package polyglue.support;

import java.nio.charset.StandardCharsets;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.atomic.AtomicReference;

/** Completes the future of one async call that native code runs. Native code calls materialize with the result and then complete with the status. */
public final class AsyncConsumer<T> {
    /** Decodes the result words and byte slots of an async call. */
    @FunctionalInterface
    public interface Decoder<T> {
        T decode(long[] words, byte[][] bytes);
    }

    /** Starts the native operation with the cancellation token the call observes. */
    @FunctionalInterface
    public interface Starter {
        int start(long[] token, AsyncConsumer<?> consumer);
    }

    // Cancelling the returned future requests the cancellation source of the call, which the native operation observes.
    private static final class Call<T> extends CompletableFuture<T> {
        private final AtomicReference<long[]> storedAuthority;

        Call(long[] source) {
            storedAuthority = new AtomicReference<>(source);
        }

        @Override
        public boolean cancel(boolean mayInterruptIfRunning) {
            release(true);
            return super.cancel(mayInterruptIfRunning);
        }

        void release(boolean cancel) {
            long[] source = storedAuthority.getAndSet(null);

            if (source != null) {
                nativeReleaseSource(source, cancel);
            }
        }
    }

    private final Decoder<T> storedDecoder;
    private final Call<T> storedCall;
    private final long[] storedToken;
    private long[] storedObserver;
    private T storedValue;
    private boolean storedMaterialized;

    private AsyncConsumer(Decoder<T> decoder, long[] source, long[] token) {
        storedDecoder = decoder;
        storedCall = new Call<>(source);
        storedToken = token;
    }

    public static <T> CompletableFuture<T> start(PolyGlueContext context, Decoder<T> decoder, Starter starter) {
        return start(context, null, decoder, starter);
    }

    // The call observes one token: the source of its future, which a declared token also requests when it is cancelled.
    public static <T> CompletableFuture<T> start(PolyGlueContext context, CancellationToken declared, Decoder<T> decoder, Starter starter) {
        long[] source = new long[4];
        long[] token = new long[4];
        PolyGlueRuntimeError.check(nativeCancellation(context.token(), source, token));
        AsyncConsumer<T> consumer = new AsyncConsumer<>(decoder, source, token);

        if (declared != null) {
            long[] observer = new long[4];
            int linked = nativeLink(declared.borrow(), source, observer);

            if (linked != 0) {
                consumer.complete(linked, null, null, null);
                return consumer.storedCall;
            }

            consumer.storedObserver = observer;
        }

        int status = starter.start(token, consumer);

        if (status != 0) {
            consumer.complete(status, null, null, null);
        }

        return consumer.storedCall;
    }

    int materialize(long[] words, byte[][] bytes) {
        try {
            storedValue = storedDecoder.decode(words, bytes);
            storedMaterialized = true;
            return 0;
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus().getCode();
        } catch (OutOfMemoryError error) {
            return PolyGlueStatus.ResourceExhausted.getCode();
        } catch (RuntimeException error) {
            return PolyGlueStatus.InvalidDescriptor.getCode();
        }
    }

    // Native code calls this once, after the operation ends, so the call releases its source and token before the future completes. A failure carries the operation, phase and message the failing side published, or null parts when it published none.
    void complete(int status, byte[] operation, byte[] phase, byte[] message) {
        storedCall.release(false);
        nativeReleaseToken(storedToken);

        if (storedObserver != null) {
            nativeReleaseObserver(storedObserver);
            storedObserver = null;
        }

        if (status != 0) {
            final PolyGlueErrorDetails details = operation != null && phase != null && message != null ? new PolyGlueErrorDetails(new String(operation, StandardCharsets.UTF_8), new String(phase, StandardCharsets.UTF_8), new String(message, StandardCharsets.UTF_8)) : null;
            storedCall.completeExceptionally(new PolyGlueRuntimeError(PolyGlueStatus.of(status), details));
            return;
        }

        if (!storedMaterialized) {
            storedCall.completeExceptionally(new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor));
            return;
        }

        storedCall.complete(storedValue);
    }

    private static native int nativeCancellation(long[] context, long[] source, long[] token);

    private static native void nativeReleaseSource(long[] source, boolean cancel);

    private static native void nativeReleaseToken(long[] token);

    private static native int nativeLink(long[] declared, long[] source, long[] observer);

    private static native void nativeReleaseObserver(long[] observer);
}
