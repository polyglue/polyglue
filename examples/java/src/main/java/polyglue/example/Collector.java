package polyglue.example;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Flow;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

/** Collects a stream one item at a time and cancels after a limit, so a check can wait for the end, the failure or the cancellation. */
final class Collector<T> implements Flow.Subscriber<T> {
    private final int storedLimit;
    private final List<T> storedItems = new ArrayList<>();
    private final CountDownLatch storedDone = new CountDownLatch(1);
    private Flow.Subscription storedSubscription;
    private Throwable storedFailure;
    private boolean storedCompleted;

    Collector(int limit) {
        storedLimit = limit;
    }

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        storedSubscription = subscription;
        subscription.request(1);
    }

    @Override
    public void onNext(T item) {
        storedItems.add(item);

        if (storedItems.size() == storedLimit) {
            storedSubscription.cancel();
            storedDone.countDown();
            return;
        }

        storedSubscription.request(1);
    }

    @Override
    public void onError(Throwable failure) {
        storedFailure = failure;
        storedDone.countDown();
    }

    @Override
    public void onComplete() {
        storedCompleted = true;
        storedDone.countDown();
    }

    /** Waits until the stream completes, fails or reaches the limit. */
    Collector<T> await() throws InterruptedException, TimeoutException {
        if (!storedDone.await(10, TimeUnit.SECONDS)) {
            throw new TimeoutException("The stream did not finish");
        }

        return this;
    }

    List<T> items() {
        return storedItems;
    }

    Throwable failure() {
        return storedFailure;
    }

    boolean completed() {
        return storedCompleted;
    }
}
