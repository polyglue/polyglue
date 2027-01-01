package polyglue.support;

import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;

/** Runs the async calls between futures and native code, which calls these methods. */
final class FutureCalls {
    private FutureCalls() {}

    static CompletableFuture<?> await(NativeCall call) {
        NativeFuture future = new NativeFuture(call);
        call.watch(future);
        return future;
    }

    static CompletableFuture<?> refuse(PolyGlueRuntimeError failure) {
        CompletableFuture<?> future = new CompletableFuture<>();
        future.completeExceptionally(failure);
        return future;
    }

    /** Gives the answer of the future of an implementation to native code once. */
    static void run(ProviderCall call, Object implementation) {
        try {
            CompletableFuture<?> future = (CompletableFuture<?>) call.invoke(null);

            if (future == null) {
                throw new IllegalStateException("The implementation returned no future");
            }

            call.onCancel(() -> future.cancel(true));
            future.whenComplete((value, failure) -> finish(call, value, failure));
        } catch (Throwable failure) {
            call.fail(failure);
        }
    }

    private static void finish(ProviderCall call, Object value, Throwable failure) {
        if (failure == null) {
            call.succeed(value);
        } else {
            call.fail(failure instanceof CompletionException && failure.getCause() != null ? failure.getCause() : failure);
        }
    }
}
