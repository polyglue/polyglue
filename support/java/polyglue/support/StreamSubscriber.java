package polyglue.support;

import java.util.Objects;
import java.util.concurrent.Flow;

/**
 * Feeds the Flow.Publisher a Java implementation returned into a new native stream, whose source native code owns.
 *
 * <p>The producer asks the publisher for one item at a time and asks for the next one only after native code took the previous one. When the stream has no room, it waits for the producer watch, which native code signals from any thread. When the subscriber cancels, the producer cancels its subscription to the publisher. No thread of its own runs: each item is offered on the thread that delivers it or on the thread that signals demand.
 */
public final class StreamSubscriber<T> implements Flow.Subscriber<T> {
    private static final int OK = 0;
    private static final int PROVIDER_FAILED = 13;
    private static final int NOT_READY = 16;

    private final StreamSink storedSink;
    private final StreamSink.Offer<T> storedOffer;
    private Flow.Subscription storedSubscription;
    private T storedPending;
    private boolean storedWaiting;
    private Integer storedCompletion;
    private Throwable storedFailure;
    private boolean storedFinished;

    private StreamSubscriber(StreamSink sink, StreamSink.Offer<T> offer) {
        storedSink = sink;
        storedOffer = offer;
    }

    /** Returns the source ticket that native code takes over, after subscribing to the publisher. */
    public static <T> long[] produce(Flow.Publisher<T> items, StreamSink.Offer<T> offer) {
        Objects.requireNonNull(items, "items");
        long[] source = new long[4];
        StreamSink sink = StreamSink.create(source);
        items.subscribe(new StreamSubscriber<>(sink, offer));
        return source;
    }

    @Override
    public synchronized void onSubscribe(Flow.Subscription subscription) {
        Objects.requireNonNull(subscription, "subscription");

        if (storedSubscription != null || storedFinished) {
            subscription.cancel();
            return;
        }

        storedSubscription = subscription;
        subscription.request(1);
    }

    @Override
    public synchronized void onNext(T item) {
        if (!storedFinished) {
            deliver(item);
        }
    }

    // A publisher may complete while the last item still waits for room, so the end follows that item.
    @Override
    public synchronized void onError(Throwable failure) {
        complete(failure instanceof PolyGlueRuntimeError error ? error.getStatus().getCode() : PROVIDER_FAILED, failure);
    }

    @Override
    public synchronized void onComplete() {
        complete(OK, null);
    }

    /** Native code calls this from any thread when the stream has room again or its subscriber went away. */
    public synchronized void signal() {
        if (!storedWaiting || storedFinished) {
            return;
        }

        storedWaiting = false;
        T item = storedPending;
        storedPending = null;
        deliver(item);
    }

    private void deliver(T item) {
        int offered;

        try {
            offered = storedSink.offer(storedOffer, item);
        } catch (PolyGlueRuntimeError error) {
            offered = error.getStatus().getCode();
        } catch (RuntimeException error) {
            offered = PROVIDER_FAILED;
        }

        if (offered == NOT_READY) {
            storedPending = item;
            storedWaiting = true;
            int watched = storedSink.watch(this);

            if (watched != OK) {
                stop(watched);
            }

            return;
        }

        if (offered != OK) {
            stop(offered);
            return;
        }

        if (storedCompletion != null) {
            finish(storedCompletion, storedFailure);
            return;
        }

        storedSubscription.request(1);
    }

    private void complete(int status, Throwable failure) {
        if (storedWaiting) {
            storedCompletion = status;
            storedFailure = failure;
            return;
        }

        finish(status, failure);
    }

    // A subscriber that cancelled already ended the stream, and a failed offer ends it with its status. Either way the publisher stops.
    private void stop(int status) {
        storedWaiting = false;
        storedPending = null;

        if (storedSubscription != null) {
            storedSubscription.cancel();
        }

        finish(status, null);
    }

    // A publisher that failed passes its failure's message to the reader.
    private void finish(int status, Throwable failure) {
        if (storedFinished) {
            return;
        }

        storedFinished = true;

        if (failure != null) {
            storedSink.fail(failure);
        } else {
            storedSink.end(status);
        }

        PolyGlueRuntimeError.check(storedSink.release());
    }
}
