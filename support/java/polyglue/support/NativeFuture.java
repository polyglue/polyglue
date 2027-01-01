package polyglue.support;

import java.util.concurrent.CompletableFuture;

/** The future of an async call that native code runs. Cancelling it cancels the call. */
final class NativeFuture extends CompletableFuture<Object> implements AsyncOutcome {
    // Null after the answer, so a future that the app keeps holds no native call.
    private volatile NativeCall storedCall;

    NativeFuture(NativeCall call) {
        storedCall = call;
    }

    @Override
    public void succeed(Object value) {
        storedCall = null;
        complete(value);
    }

    @Override
    public void fail(PolyGlueRuntimeError error) {
        storedCall = null;
        completeExceptionally(error);
    }

    @Override
    public boolean cancel(boolean mayInterruptIfRunning) {
        // The future is cancelled first, because the native call can end inside the request and would complete it with an ordinary failure.
        boolean cancelled = super.cancel(mayInterruptIfRunning);
        NativeCall call = storedCall;

        if (call != null) {
            call.cancel();
        }

        return cancelled;
    }
}
