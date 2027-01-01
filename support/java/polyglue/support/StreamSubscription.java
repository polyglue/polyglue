package polyglue.support;

import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicLong;

/** Delivers the items of a native stream to its subscriber, one for each one it asked for. */
final class StreamSubscription implements Flow.Subscription {
    private final NativeStream storedStream;
    private final Flow.Subscriber<? super Object> storedSubscriber;
    private final AtomicLong storedDemand = new AtomicLong();
    private final AtomicInteger storedWork = new AtomicInteger();
    private volatile boolean storedCancelled;
    private volatile Throwable storedInvalidRequest;
    private volatile boolean storedWatching;

    // Only the drain reads and writes these fields.
    private boolean storedRequested;
    private boolean storedFinished;

    StreamSubscription(NativeStream stream, Flow.Subscriber<? super Object> subscriber) {
        storedStream = stream;
        storedSubscriber = subscriber;
    }

    @Override
    public void request(long count) {
        if (count <= 0) {
            storedInvalidRequest = new IllegalArgumentException("A subscriber must request a positive number of items");
        } else {
            storedDemand.getAndAccumulate(count, (current, added) -> current + added < 0 ? Long.MAX_VALUE : current + added);
        }

        drain();
    }

    @Override
    public void cancel() {
        storedCancelled = true;
        drain();
    }

    // Only one thread runs the loop at a time, and news that arrives meanwhile makes it run once more.
    void drain() {
        if (storedWork.getAndIncrement() != 0) {
            return;
        }

        do {
            step();
        } while (storedWork.decrementAndGet() != 0);
    }

    private void step() {
        if (storedFinished) {
            return;
        }

        if (storedInvalidRequest != null) {
            finish(storedInvalidRequest);
            return;
        }

        try {
            deliver();
        } catch (PolyGlueRuntimeError error) {
            finish(error);
        }
    }

    private void deliver() {
        while (!storedCancelled) {
            // The end needs no demand, so the subscription looks for it without one, and an item only arrives after its request.
            if (!storedRequested && storedDemand.get() > 0) {
                storedStream.request(1);
                storedRequested = true;
            }

            // A stream watches once, and the next look waits for its news.
            if (storedWatching) {
                return;
            }

            Object item = storedStream.next();

            if (item == NativeStream.PENDING) {
                storedWatching = true;
                storedStream.watch(this::wake);
                return;
            }

            if (item == NativeStream.END) {
                finish(null);
                return;
            }

            storedRequested = false;
            storedDemand.decrementAndGet();
            pass(item);
        }

        finish(null);
    }

    private void wake() {
        storedWatching = false;
        drain();
    }

    // A subscriber that throws breaks the Flow contract, so the subscription ends before the failure reaches its caller.
    private void pass(Object item) {
        try {
            storedSubscriber.onNext(item);
        } catch (RuntimeException | Error error) {
            storedCancelled = true;
            finish(null);
            throw error;
        }
    }

    private void finish(Throwable failure) {
        storedFinished = true;
        storedStream.cancel();
        storedStream.release();

        if (storedCancelled) {
            return;
        }

        if (failure == null) {
            storedSubscriber.onComplete();
        } else {
            storedSubscriber.onError(failure);
        }
    }
}
