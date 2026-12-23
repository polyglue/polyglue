package polyglue.support;

import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.function.Supplier;

/** Runs one async operation that a Java implementation provides as a CompletableFuture and reports its outcome to native code once. */
public final class FutureProvider {
    /** Encodes the result of a Java implementation into the result words and byte slots. */
    @FunctionalInterface
    public interface Encoder<T> {
        void encode(T value);
    }

    /** Native code calls signal() once, from any thread, when the caller of the running operation cancels it. */
    private static final class Departure {
        private final CompletableFuture<?> storedFuture;

        private Departure(CompletableFuture<?> future) {
            storedFuture = future;
        }

        public void signal() {
            storedFuture.cancel(true);
        }
    }

    private FutureProvider() {}

    public static <T> int dispatch(long[] execution, Supplier<CompletableFuture<T>> start, Encoder<T> encode, AsyncProvider.Finish finish) {
        if (AsyncProvider.cancelled(execution)) {
            AsyncProvider.fail(finish, ProviderFailure.of(PolyGlueStatus.Cancelled));
            return 0;
        }

        try {
            CompletableFuture<T> future = started(start);
            // A caller that cancels while the future runs cancels the future, whose outcome then ends the operation.
            AsyncProvider.watch(execution, new Departure(future));
            future.whenComplete((value, failure) -> end(value, failure, encode, finish));
        } catch (Throwable failure) {
            AsyncProvider.fail(finish, ProviderFailure.of(failure));
        }

        return 0;
    }

    private static <T> CompletableFuture<T> started(Supplier<CompletableFuture<T>> start) {
        CompletableFuture<T> future = start.get();

        if (future == null) {
            throw new IllegalStateException("The implementation returned no future");
        }

        return future;
    }

    private static <T> void end(T value, Throwable failure, Encoder<T> encode, AsyncProvider.Finish finish) {
        if (failure != null) {
            AsyncProvider.fail(finish, ProviderFailure.of(failure instanceof CompletionException && failure.getCause() != null ? failure.getCause() : failure));
            return;
        }

        try {
            encode.encode(value);
        } catch (Throwable error) {
            AsyncProvider.fail(finish, ProviderFailure.of(error));
            return;
        }

        AsyncProvider.succeed(finish);
    }
}
