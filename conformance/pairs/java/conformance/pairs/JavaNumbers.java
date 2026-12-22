package conformance.pairs;

import java.util.concurrent.Flow;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicLong;

/** Publishes the numbers from zero up to the count, each one only when the subscriber asks for it, then completes or fails. */
final class JavaNumbers implements Flow.Publisher<Integer>, Flow.Subscription {
    private final int count;
    private final RuntimeException failure;
    private final AtomicLong demand = new AtomicLong();
    private final AtomicInteger draining = new AtomicInteger();
    private final AtomicInteger next = new AtomicInteger();
    private volatile Flow.Subscriber<? super Integer> subscriber;
    private volatile boolean done;

    JavaNumbers(int count, RuntimeException failure) {
        this.count = count;
        this.failure = failure;
    }

    int produced() {
        return next.get();
    }

    boolean active() {
        return !done;
    }

    @Override
    public void subscribe(Flow.Subscriber<? super Integer> reader) {
        subscriber = reader;
        reader.onSubscribe(this);
    }

    @Override
    public void request(long items) {
        demand.addAndGet(items);
        drain();
    }

    @Override
    public void cancel() {
        done = true;
    }

    // One drain runs at a time, so a request made inside onNext never nests.
    private void drain() {
        if (draining.getAndIncrement() != 0) {
            return;
        }

        do {
            while (!done && next.get() < count && demand.get() > 0) {
                demand.decrementAndGet();
                subscriber.onNext(next.getAndIncrement());
            }

            if (!done && next.get() == count) {
                finish();
            }
        } while (draining.decrementAndGet() != 0);
    }

    private void finish() {
        done = true;

        if (failure == null) {
            subscriber.onComplete();
        } else {
            subscriber.onError(failure);
        }
    }
}
