package polyglue.support;

import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicLong;

/**
 * Publishes a native stream as a java.util.concurrent.Flow.Publisher.
 *
 * <p>The publisher owns the source until a subscriber subscribes, so the collector releases the source of a publisher nobody subscribes to. Subscribing consumes the source, so a second subscriber receives a stale handle error. Each item is requested from native code only after the subscriber asked for it, the end of the stream reaches a subscriber that asked for nothing, and every signal reaches the subscriber from one drain at a time, on the thread that requested more items or on the thread where native code produced them.
 */
public final class StreamPublisher<T> implements Flow.Publisher<T> {
    private final StreamSubscription.Source storedSource;
    private final StreamSubscription.Take<T> storedTake;

    private StreamPublisher(long[] source, StreamSubscription.Take<T> take) {
        storedSource = new StreamSubscription.Source(source);
        storedTake = take;
    }

    public static <T> Flow.Publisher<T> publisher(long[] source, StreamSubscription.Take<T> take) {
        return new StreamPublisher<>(source, take);
    }

    @Override
    public void subscribe(Flow.Subscriber<? super T> subscriber) {
        java.util.Objects.requireNonNull(subscriber, "subscriber");
        long[] subscription = new long[4];
        int status = storedSource.subscribe(subscription);

        if (status != 0) {
            subscriber.onSubscribe(new Refused());
            subscriber.onError(new PolyGlueRuntimeError(PolyGlueStatus.of(status)));
            return;
        }

        Subscription<T> active = new Subscription<>(subscription, storedTake, subscriber);
        subscriber.onSubscribe(active);
        // A stream can end before the subscriber asks for an item, so the subscription watches for the end from the start.
        active.drain();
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
        private final StreamSubscription.Take<T> storedTake;
        private final Flow.Subscriber<? super T> storedSubscriber;
        private final AtomicLong storedDemand = new AtomicLong();
        private final AtomicInteger storedWork = new AtomicInteger();
        private volatile boolean storedCancelled;
        private volatile Throwable storedInvalidRequest;
        private volatile boolean storedWatching;
        private boolean storedRequested;
        private boolean storedFinished;

        Subscription(long[] subscription, StreamSubscription.Take<T> take, Flow.Subscriber<? super T> subscriber) {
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
                StreamSubscription.cancel(storedSubscription);
                finish(storedCancelled ? null : storedInvalidRequest);
                return;
            }

            while (!storedCancelled) {
                // The end needs no demand, so the subscription takes and watches without it, and an item only arrives after its request.
                if (!storedRequested && storedDemand.get() > 0) {
                    int requested = StreamSubscription.request(storedSubscription, 1);

                    if (requested != 0) {
                        finish(new PolyGlueRuntimeError(PolyGlueStatus.of(requested)));
                        return;
                    }

                    storedRequested = true;
                }

                // A subscription watches once, and the next take waits for its signal.
                if (storedWatching) {
                    return;
                }

                StreamEvent<T> event;

                try {
                    event = storedTake.take(storedSubscription);
                } catch (PolyGlueRuntimeError error) {
                    StreamSubscription.cancel(storedSubscription);
                    finish(error);
                    return;
                }

                if (event.getStatus() == PolyGlueStatus.NotReady.getCode()) {
                    storedWatching = true;
                    int watched = StreamSubscription.watch(storedSubscription, this);

                    if (watched != 0) {
                        storedWatching = false;
                        finish(new PolyGlueRuntimeError(PolyGlueStatus.of(watched)));
                    }

                    return;
                }

                storedRequested = false;

                if (event.getStatus() != 0) {
                    finish(new PolyGlueRuntimeError(PolyGlueStatus.of(event.getStatus())));
                    return;
                }

                if (event.getKind() == StreamEvent.END) {
                    finish(event.getTerminal() == 0 ? null : new PolyGlueRuntimeError(PolyGlueStatus.of(event.getTerminal())));
                    return;
                }

                if (event.getKind() != StreamEvent.ITEM) {
                    finish(new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor));
                    return;
                }

                storedDemand.decrementAndGet();

                try {
                    storedSubscriber.onNext(event.getItem());
                } catch (RuntimeException error) {
                    // A subscriber that throws breaks the Flow contract, so the subscription ends before the failure reaches its caller.
                    storedCancelled = true;
                    StreamSubscription.cancel(storedSubscription);
                    finish(null);
                    throw error;
                }
            }
        }

        private void finish(Throwable failure) {
            storedFinished = true;
            StreamSubscription.release(storedSubscription);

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
}
