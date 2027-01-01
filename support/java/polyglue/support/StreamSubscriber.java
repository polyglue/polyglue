package polyglue.support;

import java.util.Objects;
import java.util.Queue;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicInteger;

/** Fills a native stream from the publisher of a Java implementation. It asks for one item at a time and for the next one only after the stream took the previous one. */
final class StreamSubscriber implements Flow.Subscriber<Object> {
    private final StreamSink storedSink;
    private final Queue<Flow.Subscription> storedOffered = new ConcurrentLinkedQueue<>();
    private final Queue<Object> storedItems = new ConcurrentLinkedQueue<>();
    private final AtomicInteger storedWork = new AtomicInteger();
    private volatile boolean storedWaiting;
    private volatile boolean storedCompleted;
    private volatile boolean storedLeft;
    private volatile Throwable storedFailure;

    // Only the drain reads and writes these fields.
    private Flow.Subscription storedSubscription;
    private boolean storedRequested;
    private boolean storedFinished;

    StreamSubscriber(StreamSink sink) {
        storedSink = sink;
    }

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        storedOffered.add(Objects.requireNonNull(subscription, "subscription"));
        drain();
    }

    @Override
    public void onNext(Object item) {
        storedItems.add(Objects.requireNonNull(item, "item"));
        drain();
    }

    // A publisher may end while its last item still waits for room, so the end follows every item it delivered.
    @Override
    public void onError(Throwable failure) {
        storedFailure = Objects.requireNonNull(failure, "failure");
        storedCompleted = true;
        drain();
    }

    @Override
    public void onComplete() {
        storedCompleted = true;
        drain();
    }

    /** The reader left the stream. */
    void leave() {
        storedLeft = true;
        drain();
    }

    private void wake() {
        storedWaiting = false;
        drain();
    }

    // Only one thread runs the loop at a time, and news that arrives meanwhile, also from inside a call the loop makes, makes it run once more.
    private void drain() {
        if (storedWork.getAndIncrement() != 0) {
            return;
        }

        do {
            step();
        } while (storedWork.decrementAndGet() != 0);
    }

    private void step() {
        acceptSubscriptions();

        if (storedFinished) {
            return;
        }

        if (storedLeft) {
            finish(new PolyGlueRuntimeError(PolyGlueStatus.Cancelled));
            return;
        }

        try {
            deliver();
        } catch (RuntimeException | Error error) {
            finish(error);
        }
    }

    // A subscriber takes one subscription, and any other one, or one that arrives after the end, is cancelled.
    private void acceptSubscriptions() {
        Flow.Subscription offered = storedOffered.poll();

        while (offered != null) {
            if (storedSubscription == null && !storedFinished) {
                storedSubscription = offered;
            } else {
                offered.cancel();
            }

            offered = storedOffered.poll();
        }
    }

    private void deliver() {
        // The completion is read before the queue, because a publisher sets it after its last item.
        boolean completed = storedCompleted;

        while (!storedWaiting && !storedItems.isEmpty()) {
            if (storedSink.offer(storedItems.peek())) {
                storedItems.remove();
                storedRequested = false;
            } else {
                storedWaiting = true;
                storedSink.watch(this::wake);
            }
        }

        if (storedWaiting) {
            return;
        }

        if (completed) {
            finish(storedFailure);
            return;
        }

        if (storedSubscription != null && !storedRequested) {
            storedRequested = true;
            storedSubscription.request(1);
        }
    }

    // Ends the stream once, and stops a publisher that has not ended by itself.
    private void finish(Throwable failure) {
        storedFinished = true;
        storedItems.clear();

        if (failure == null) {
            storedSink.end();
        } else {
            storedSink.fail(failure);
        }

        if (storedSubscription != null && !storedCompleted) {
            storedSubscription.cancel();
        }
    }
}
