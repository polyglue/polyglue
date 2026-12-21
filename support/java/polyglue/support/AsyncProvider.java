package polyglue.support;

import java.util.concurrent.CancellationException;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.function.IntConsumer;
import java.util.function.Supplier;

/** Runs one async operation that a Java implementation provides and reports its outcome to native code once. */
public final class AsyncProvider {
    /** Encodes the result of a Java implementation into the result words and byte slots. */
    @FunctionalInterface
    public interface Encoder<T> {
        void encode(T value);
    }

    private AsyncProvider() {}

    public static <T> int dispatch(long[] execution, Supplier<CompletableFuture<T>> start, Encoder<T> encode, IntConsumer finish) {
        if (nativeCancelled(execution)) {
            finish.accept(PolyGlueStatus.Cancelled.getCode());
            return 0;
        }

        CompletableFuture<T> future;

        try {
            future = start.get();
        } catch (Throwable failure) {
            finish.accept(status(failure));
            return 0;
        }

        if (future == null) {
            finish.accept(PolyGlueStatus.ProviderFailed.getCode());
            return 0;
        }

        future.whenComplete((value, failure) -> finish.accept(failure != null ? status(failure) : encoded(encode, value)));
        return 0;
    }

    private static <T> int encoded(Encoder<T> encode, T value) {
        try {
            encode.encode(value);
            return 0;
        } catch (Throwable failure) {
            return status(failure);
        }
    }

    // A PolyGlue error keeps its status, a cancelled future reports Cancelled and anything else is a provider failure.
    private static int status(Throwable failure) {
        Throwable cause = failure instanceof CompletionException && failure.getCause() != null ? failure.getCause() : failure;

        if (cause instanceof PolyGlueRuntimeError) {
            return ((PolyGlueRuntimeError) cause).getStatus().getCode();
        }

        if (cause instanceof CancellationException) {
            return PolyGlueStatus.Cancelled.getCode();
        }

        if (cause instanceof OutOfMemoryError) {
            return PolyGlueStatus.ResourceExhausted.getCode();
        }

        return PolyGlueStatus.ProviderFailed.getCode();
    }

    private static native boolean nativeCancelled(long[] execution);
}
