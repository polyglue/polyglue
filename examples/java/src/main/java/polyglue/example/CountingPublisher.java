package polyglue.example;

import java.util.Objects;
import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicLong;
import java.util.function.LongFunction;

// Publishes count items made from their index, only as the subscriber requests them, then completes or fails. One drain runs at a time, so a request made inside onNext never recurses.
final class CountingPublisher<T> implements Flow.Publisher<T> {
    private final long storedCount;
    private final LongFunction<T> storedItem;
    private final RuntimeException storedFailure;
    private final AtomicBoolean storedCancelled = new AtomicBoolean();

    CountingPublisher(long count, LongFunction<T> item, RuntimeException failure) {
        storedCount = count;
        storedItem = item;
        storedFailure = failure;
    }

    // Whether the subscriber cancelled before the publisher ran out of items.
    boolean cancelled() {
        return storedCancelled.get();
    }

    @Override
    public void subscribe(Flow.Subscriber<? super T> subscriber) {
        Objects.requireNonNull(subscriber, "subscriber");
        subscriber.onSubscribe(new Counting(subscriber));
    }

    private final class Counting implements Flow.Subscription {
        private final Flow.Subscriber<? super T> storedSubscriber;
        private final AtomicLong storedDemand = new AtomicLong();
        private final AtomicInteger storedDraining = new AtomicInteger();
        private long storedNext;
        private boolean storedDone;

        Counting(Flow.Subscriber<? super T> subscriber) {
            storedSubscriber = subscriber;
        }

        @Override
        public void request(long count) {
            storedDemand.addAndGet(count);
            drain();
        }

        @Override
        public void cancel() {
            storedCancelled.set(true);
        }

        private void drain() {
            if (storedDraining.getAndIncrement() != 0) {
                return;
            }

            do {
                while (!storedDone && !storedCancelled.get() && storedNext < storedCount && storedDemand.get() > 0) {
                    storedDemand.decrementAndGet();
                    storedSubscriber.onNext(storedItem.apply(storedNext));
                    storedNext += 1;
                }

                if (!storedDone && !storedCancelled.get() && storedNext == storedCount) {
                    storedDone = true;

                    if (storedFailure != null) {
                        storedSubscriber.onError(storedFailure);
                    } else {
                        storedSubscriber.onComplete();
                    }
                }
            } while (storedDraining.decrementAndGet() != 0);
        }
    }
}
