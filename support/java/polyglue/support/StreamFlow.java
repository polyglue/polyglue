package polyglue.support;

import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicLong;

/**
 * Publishes a native stream as a java.util.concurrent.Flow.Publisher.
 *
 * <p>The publisher owns the source until a subscriber subscribes, so the collector releases the source of a publisher nobody subscribes to. Subscribing consumes the source, so a second subscriber receives a stale handle error. Each item is requested from native code only after the subscriber asked for it, and every signal reaches the subscriber from one drain at a time, on the thread that requested more items or on the thread where native code produced them.
 */
public final class StreamFlow<T> implements Flow.Publisher<T> {
    /** Takes the next event of a subscription. Generated code decodes the item of each stream type. */
    @FunctionalInterface
    public interface Take<T> {
        StreamEvent<T> take(long[] subscription);
    }

    private static final int ITEM = 1;
    private static final int END = 2;

    private final PolyGlueHandle storedSource;
    private final Take<T> storedTake;

    private StreamFlow(long[] source, Take<T> take) {
        storedSource = new PolyGlueHandle(source, StreamFlow::nativeRelease);
        storedTake = take;
    }

    public static <T> Flow.Publisher<T> publisher(long[] source, Take<T> take) {
        return new StreamFlow<>(source, take);
    }

    @Override
    public void subscribe(Flow.Subscriber<? super T> subscriber) {
        java.util.Objects.requireNonNull(subscriber, "subscriber");
        long[] subscription = new long[4];
        int status;

        try {
            status = nativeSubscribe(storedSource.transfer(), subscription);
        } catch (PolyGlueRuntimeError error) {
            status = error.getStatus().getCode();
        }

        if (status != 0) {
            subscriber.onSubscribe(new Refused());
            subscriber.onError(new PolyGlueRuntimeError(PolyGlueStatus.of(status)));
            return;
        }

        Subscription<T> active = new Subscription<>(subscription, storedTake, subscriber);
        subscriber.onSubscribe(active);
    }

    // A subscription that never started has nothing to request or cancel.
    private static final class Refused implements Flow.Subscription {
        @Override
        public void request(long count) {}

        @Override
        public void cancel() {}
    }

    // Native code calls signal() from any thread when a watched subscription has an event, and the drain delivers it.
    static final class Subscription<T> implements Flow.Subscription {
        private final long[] storedSubscription;
        private final Take<T> storedTake;
        private final Flow.Subscriber<? super T> storedSubscriber;
        private final AtomicLong storedDemand = new AtomicLong();
        private final AtomicInteger storedWork = new AtomicInteger();
        private volatile boolean storedCancelled;
        private volatile Throwable storedInvalidRequest;
        private volatile boolean storedWatching;
        private boolean storedRequested;
        private boolean storedFinished;

        Subscription(long[] subscription, Take<T> take, Flow.Subscriber<? super T> subscriber) {
            storedSubscription = subscription;
            storedTake = take;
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

        public void signal() {
            storedWatching = false;
            drain();
        }

        // Only one thread runs the loop at a time, and a signal that arrives meanwhile makes it run once more.
        private void drain() {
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

            if (storedCancelled || storedInvalidRequest != null) {
                // A subscriber that stops early cancels the subscription, so the producer stops offering items.
                nativeCancel(storedSubscription);
                finish(storedCancelled ? null : storedInvalidRequest);
                return;
            }

            // A subscription watches once, and the next take waits for its signal.
            while (storedDemand.get() > 0 && !storedCancelled && !storedWatching) {
                if (!storedRequested) {
                    int requested = nativeRequest(storedSubscription, 1);

                    if (requested != 0) {
                        finish(new PolyGlueRuntimeError(PolyGlueStatus.of(requested)));
                        return;
                    }

                    storedRequested = true;
                }

                StreamEvent<T> event;

                try {
                    event = storedTake.take(storedSubscription);
                } catch (PolyGlueRuntimeError error) {
                    nativeCancel(storedSubscription);
                    finish(error);
                    return;
                }

                if (event.storedStatus == PolyGlueStatus.NotReady.getCode()) {
                    storedWatching = true;
                    int watched = nativeWatch(storedSubscription, this);

                    if (watched != 0) {
                        storedWatching = false;
                        finish(new PolyGlueRuntimeError(PolyGlueStatus.of(watched)));
                    }

                    return;
                }

                storedRequested = false;

                if (event.storedStatus != 0) {
                    finish(new PolyGlueRuntimeError(PolyGlueStatus.of(event.storedStatus)));
                    return;
                }

                if (event.storedKind == END) {
                    finish(event.storedTerminal == 0 ? null : new PolyGlueRuntimeError(PolyGlueStatus.of(event.storedTerminal)));
                    return;
                }

                if (event.storedKind != ITEM) {
                    finish(new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor));
                    return;
                }

                storedDemand.decrementAndGet();

                try {
                    storedSubscriber.onNext(event.storedItem);
                } catch (RuntimeException error) {
                    // A subscriber that throws breaks the Flow contract, so the subscription ends before the failure reaches its caller.
                    storedCancelled = true;
                    nativeCancel(storedSubscription);
                    finish(null);
                    throw error;
                }
            }
        }

        private void finish(Throwable failure) {
            storedFinished = true;
            nativeRelease(storedSubscription);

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

    private static native int nativeSubscribe(long[] source, long[] output);

    private static native int nativeRequest(long[] subscription, long count);

    private static native int nativeWatch(long[] subscription, Object signal);

    private static native int nativeCancel(long[] subscription);

    private static native int nativeRelease(long[] ticket);
}
