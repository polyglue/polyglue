package polyglue.support;

import java.util.concurrent.CompletableFuture;

/** Runs one async call that native code runs as a CompletableFuture. Cancelling the future requests the cancellation the native operation observes. */
public final class FutureConsumer<T> extends CompletableFuture<T> implements AsyncConsumer.Outcome<T> {
    private volatile AsyncConsumer.Call storedCall;

    private FutureConsumer() {}

    public static <T> CompletableFuture<T> start(PolyGlueContext context, AsyncConsumer.Decoder<T> decoder, AsyncConsumer.Starter starter) {
        return start(context, null, decoder, starter);
    }

    public static <T> CompletableFuture<T> start(PolyGlueContext context, CancellationToken declared, AsyncConsumer.Decoder<T> decoder, AsyncConsumer.Starter starter) {
        FutureConsumer<T> future = new FutureConsumer<>();
        future.storedCall = AsyncConsumer.start(context, declared, decoder, starter, future);
        return future;
    }

    @Override
    public void succeed(T value) {
        complete(value);
    }

    @Override
    public void fail(PolyGlueRuntimeError error) {
        completeExceptionally(error);
    }

    @Override
    public boolean cancel(boolean mayInterruptIfRunning) {
        // The future is cancelled first, because the native operation can end inside the request and would complete it with an ordinary failure.
        final boolean cancelled = super.cancel(mayInterruptIfRunning);
        final AsyncConsumer.Call call = storedCall;

        if (call != null) {
            call.cancel();
        }

        return cancelled;
    }
}
