package polyglue.support;

import java.util.Objects;
import java.util.Queue;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * Feeds the Flow.Publisher a Java implementation returned into a new native stream, whose source native code owns.
 *
 * <p>The producer asks the publisher for one item at a time and asks for the next one only after native code took the previous one. When the stream has no room, it waits for the producer watch, which native code signals from any thread. When the reader leaves, the producer cancels its subscription to the publisher at once, also while the publisher has nothing to offer. No thread of its own runs and it holds no lock while it calls the publisher or native code: every signal is recorded, and one drain at a time handles them on the thread that delivered the item, the demand or the cancellation.
 */
public final class StreamSubscriber<T> implements Flow.Subscriber<T> {
    private static final int OK = 0;
    private static final int CANCELLED = 14;
    private static final int NOT_READY = 16;

    private final StreamSink storedSink;
    private final StreamSink.Offer<T> storedOffer;
    private final Queue<Flow.Subscription> storedOffered = new ConcurrentLinkedQueue<>();
    private final Queue<T> storedItems = new ConcurrentLinkedQueue<>();
    private final AtomicInteger storedWork = new AtomicInteger();
    private volatile boolean storedWaiting;
    private volatile boolean storedCompleted;
    private volatile boolean storedCancelled;
    private volatile Throwable storedFailure;

    // Only the drain reads and writes these fields.
    private Flow.Subscription storedSubscription;
    private boolean storedRequested;
    private boolean storedFinished;

    private StreamSubscriber(StreamSink sink, StreamSink.Offer<T> offer) {
        storedSink = sink;
        storedOffer = offer;
    }

    /** Returns the source ticket that native code takes over, after subscribing to the publisher. A publisher that throws instead of accepting the subscriber fails the call, which then keeps neither end of the stream. */
    public static <T> long[] produce(Flow.Publisher<T> items, StreamSink.Offer<T> offer) {
        Objects.requireNonNull(items, "items");
        long[] source = new long[4];
        StreamSubscriber<T> subscriber = new StreamSubscriber<>(StreamSink.create(source), offer);

        try {
            PolyGlueRuntimeError.check(subscriber.storedSink.watchCancel(subscriber.new Departure()));
            items.subscribe(subscriber);
        } catch (RuntimeException | Error error) {
            subscriber.leave();
            StreamSubscription.release(source);
            throw error;
        }

        return source;
    }

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        storedOffered.add(Objects.requireNonNull(subscription, "subscription"));
        drain();
    }

    @Override
    public void onNext(T item) {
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

    /** Native code calls this from any thread when the stream has room again. */
    public void signal() {
        storedWaiting = false;
        drain();
    }

    private void leave() {
        storedCancelled = true;
        drain();
    }

    // Only one thread runs the loop at a time, and a signal that arrives meanwhile, also from inside a call the loop makes, makes it run once more.
    private void drain() {
        if (storedWork.getAndIncrement() != 0) {
            return;
        }

        do {
            boolean advanced = true;

            while (advanced) {
                advanced = advance();
            }
        } while (storedWork.decrementAndGet() != 0);
    }

    // Takes one step and returns whether another one may follow at once.
    private boolean advance() {
        acceptSubscriptions();

        if (storedFinished) {
            return false;
        }

        if (storedCancelled) {
            finish(CANCELLED, null);
            return false;
        }

        if (storedWaiting) {
            return false;
        }

        // The completion is read before the queue, because a publisher sets it after its last item.
        final boolean completed = storedCompleted;
        final T item = storedItems.peek();

        if (item != null) {
            return deliver(item);
        }

        if (completed) {
            finish(OK, storedFailure);
            return false;
        }

        if (storedSubscription != null && !storedRequested) {
            storedRequested = true;
            request();
        }

        return false;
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

    private void request() {
        try {
            storedSubscription.request(1);
        } catch (RuntimeException | Error error) {
            finish(OK, error);
        }
    }

    private boolean deliver(T item) {
        int offered;

        try {
            offered = storedSink.offer(storedOffer, item);
        } catch (RuntimeException | Error error) {
            finish(OK, error);
            return false;
        }

        if (offered == NOT_READY) {
            storedWaiting = true;
            int watched = storedSink.watch(this);

            if (watched != OK) {
                finish(watched, null);
            }

            return false;
        }

        if (offered != OK) {
            finish(offered, null);
            return false;
        }

        storedItems.remove();
        storedRequested = false;
        return true;
    }

    // Ends the stream once. A failure passes its message to the reader, and a publisher that has not ended by itself stops.
    private void finish(int status, Throwable failure) {
        storedFinished = true;
        storedItems.clear();

        if (failure != null) {
            storedSink.fail(failure);
        } else {
            storedSink.end(status);
        }

        final int released = storedSink.release();

        if (storedSubscription != null && !storedCompleted) {
            storedSubscription.cancel();
        }

        PolyGlueRuntimeError.check(released);
    }

    // Native code signals this once, when the reader cancels the stream or drops it unread.
    private final class Departure {
        public void signal() {
            leave();
        }
    }
}
